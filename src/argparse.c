#include "argparse.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *type_name(arg_type type) {
    switch (type) {
    case ARG_STRING: return "string";
    case ARG_BOOL:   return "bool";
    case ARG_INT:    return "int";
    }
    return "?";
}

static bool same_word(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return false;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static bool is_help(const char *s) {
    return strcmp(s, "--help") == 0 || strcmp(s, "-h") == 0;
}

/* A leading '-' followed by a non-digit introduces a flag; "-5" is a value. */
static bool is_flag_token(const char *s) {
    return s[0] == '-' && s[1] != '\0' && !isdigit((unsigned char)s[1]);
}

static bool has_inline_value(const char *s) {
    return strchr(s + 1, '=') != NULL;
}

static size_t positional_count(const arg_field *fields, size_t count) {
    size_t n = 0;
    for (size_t i = 0; i < count; i++)
        if (!fields[i].is_flag)
            n++;
    return n;
}

static const arg_field *nth_positional(const arg_field *fields, size_t count,
                                       size_t wanted) {
    size_t n = 0;
    for (size_t i = 0; i < count; i++) {
        if (fields[i].is_flag)
            continue;
        if (n++ == wanted)
            return &fields[i];
    }
    return NULL;
}

static const arg_field *find_flag(const arg_field *g, size_t gn,
                                  const arg_field *c, size_t cn,
                                  const char *name, size_t len) {
    for (size_t i = 0; i < gn; i++)
        if (g[i].is_flag && strlen(g[i].name) == len &&
            strncmp(g[i].name, name, len) == 0)
            return &g[i];
    for (size_t i = 0; i < cn; i++)
        if (c[i].is_flag && strlen(c[i].name) == len &&
            strncmp(c[i].name, name, len) == 0)
            return &c[i];
    return NULL;
}

static int find_command_index(int argc, char **argv, size_t global_pos) {
    size_t seen = 0;
    for (int i = 1; i < argc; i++) {
        if (is_flag_token(argv[i])) {
            if (!has_inline_value(argv[i]) && i + 1 < argc)
                i++; /* the next token is the flag's value */
            continue;
        }
        if (seen == global_pos)
            return i;
        seen++;
    }
    return -1;
}

static void write_value(const arg_field *field, arg_value value, void *base) {
    void *dst = (char *)base + field->offset;
    switch (field->type) {
    case ARG_STRING: *(const char **)dst = value.s; break;
    case ARG_BOOL:   *(bool *)dst = value.b; break;
    case ARG_INT:    *(int *)dst = value.i; break;
    }
}

static bool parse_value(const arg_field *field, const char *token,
                        arg_value *out, const char *prog, const arg_cmd *cmd) {
    switch (field->type) {
    case ARG_STRING:
        out->s = token;
        return true;

    case ARG_BOOL:
        if (same_word(token, "true") || same_word(token, "yes") || strcmp(token, "1") == 0) {
            out->b = true;
            return true;
        }
        if (same_word(token, "false") || same_word(token, "no") || strcmp(token, "0") == 0) {
            out->b = false;
            return true;
        }
        break;

    case ARG_INT: {
        char *end = NULL;
        errno = 0;
        long value = strtol(token, &end, 10);
        if (token[0] != '\0' && end != token && *end == '\0' && errno != ERANGE &&
            value >= INT_MIN && value <= INT_MAX) {
            out->i = (int)value;
            return true;
        }
        break;
    }
    }

    fprintf(stderr, "%s: %s: invalid value for '%s': '%s' (expected %s)\n",
            prog, cmd ? cmd->name : "global args", field->name, token,
            type_name(field->type));
    return false;
}

static void print_value(FILE *out, const arg_field *field) {
    switch (field->type) {
    case ARG_STRING:
        if (field->def.s)
            fprintf(out, "\"%s\"", field->def.s);
        else
            fputs("none", out);
        break;
    case ARG_BOOL:
        fputs(field->def.b ? "true" : "false", out);
        break;
    case ARG_INT:
        fprintf(out, "%d", field->def.i);
        break;
    }
}

static void print_fields(FILE *out, const arg_field *fields, size_t count,
                         bool flags) {
    for (size_t i = 0; i < count; i++) {
        if (fields[i].is_flag != flags)
            continue;
        if (flags)
            fprintf(out, "  -%-15s %-7s", fields[i].name, type_name(fields[i].type));
        else
            fprintf(out, "  %-16s %-7s", fields[i].name, type_name(fields[i].type));
        if (fields[i].help)
            fprintf(out, "  %s", fields[i].help);
        if (flags) {
            fputs(" [default: ", out);
            print_value(out, &fields[i]);
            fputc(']', out);
        }
        fputc('\n', out);
    }
}

static void print_usage(FILE *out, const char *prog, const arg_parser *p,
                        const arg_cmd *cmd) {
    fprintf(out, "Usage: %s", prog);
    for (size_t i = 0; i < p->global_field_count; i++)
        if (!p->global_fields[i].is_flag)
            fprintf(out, " <%s>", p->global_fields[i].name);
    for (size_t i = 0; i < p->global_field_count; i++)
        if (p->global_fields[i].is_flag)
            fprintf(out, " [-%s VALUE]", p->global_fields[i].name);
    if (cmd) {
        fprintf(out, " %s", cmd->name);
        for (size_t i = 0; i < cmd->field_count; i++)
            if (!cmd->fields[i].is_flag)
                fprintf(out, " <%s>", cmd->fields[i].name);
        for (size_t i = 0; i < cmd->field_count; i++)
            if (cmd->fields[i].is_flag)
                fprintf(out, " [-%s VALUE]", cmd->fields[i].name);
    } else {
        fprintf(out, " <command> [args...]");
    }
    fputc('\n', out);
}

static void print_global_help(const char *prog, const arg_parser *p) {
    print_usage(stdout, prog, p, NULL);
    if (p->description)
        printf("\n%s\n", p->description);

    if (positional_count(p->global_fields, p->global_field_count)) {
        printf("\nGlobal arguments:\n");
        print_fields(stdout, p->global_fields, p->global_field_count, false);
    }
    for (size_t i = 0; i < p->global_field_count; i++) {
        if (p->global_fields[i].is_flag) {
            printf("\nGlobal flags:\n");
            print_fields(stdout, p->global_fields, p->global_field_count, true);
            break;
        }
    }

    printf("\nCommands:\n");
    for (size_t i = 0; i < p->cmd_count; i++)
        printf("  %-16s %s\n", p->cmds[i]->name,
               p->cmds[i]->help ? p->cmds[i]->help : "");

    printf("\nUse '%s --help <command>' for command-specific help.\n", prog);
}

static void print_command_help(const char *prog, const arg_parser *p,
                               const arg_cmd *cmd) {
    print_usage(stdout, prog, p, cmd);
    if (cmd->help)
        printf("\n%s\n", cmd->help);

    if (positional_count(p->global_fields, p->global_field_count)) {
        printf("\nGlobal arguments:\n");
        print_fields(stdout, p->global_fields, p->global_field_count, false);
    }
    for (size_t i = 0; i < p->global_field_count; i++) {
        if (p->global_fields[i].is_flag) {
            printf("\nGlobal flags:\n");
            print_fields(stdout, p->global_fields, p->global_field_count, true);
            break;
        }
    }

    if (positional_count(cmd->fields, cmd->field_count)) {
        printf("\nArguments:\n");
        print_fields(stdout, cmd->fields, cmd->field_count, false);
    }
    for (size_t i = 0; i < cmd->field_count; i++) {
        if (cmd->fields[i].is_flag) {
            printf("\nFlags:\n");
            print_fields(stdout, cmd->fields, cmd->field_count, true);
            break;
        }
    }
}

static const arg_cmd *find_command(const arg_parser *p, const char *name) {
    for (size_t i = 0; i < p->cmd_count; i++)
        if (strcmp(p->cmds[i]->name, name) == 0)
            return p->cmds[i];
    return NULL;
}

int argparser_run(int argc, char **argv, const arg_parser *p) {
    const char *prog = (argc > 0 && argv[0]) ? argv[0] : "stego";

    if (argc < 2) {
        print_global_help(prog, p);
        return 0;
    }

    /* --help [command] */
    if (is_help(argv[1])) {
        if (argc >= 3) {
            const arg_cmd *cmd = find_command(p, argv[2]);
            if (!cmd) {
                fprintf(stderr, "%s: unknown command '%s'\n", prog, argv[2]);
                return 1;
            }
            print_command_help(prog, p, cmd);
        } else {
            print_global_help(prog, p);
        }
        return 0;
    }

    size_t global_pos = positional_count(p->global_fields, p->global_field_count);
    int cmd_index = find_command_index(argc, argv, global_pos);

    for (int i = 1; i < argc; i++) {
        if (is_help(argv[i])) {
            if (cmd_index >= 0) {
                const arg_cmd *cmd = find_command(p, argv[cmd_index]);
                if (cmd) {
                    print_command_help(prog, p, cmd);
                    return 0;
                }
            }
            print_global_help(prog, p);
            return 0;
        }
    }

    if (cmd_index < 0) {
        size_t seen = 0;
        for (int i = 1; i < argc; i++) {
            if (is_flag_token(argv[i])) {
                if (!has_inline_value(argv[i]) && i + 1 < argc)
                    i++;
                continue;
            }
            seen++;
        }
        if (seen < global_pos)
            fprintf(stderr, "%s: missing global argument '%s'\n", prog,
                    nth_positional(p->global_fields, p->global_field_count, seen)->name);
        else
            fprintf(stderr, "%s: missing command\n", prog);
        print_usage(stderr, prog, p, NULL);
        return 1;
    }

    const arg_cmd *cmd = find_command(p, argv[cmd_index]);
    if (!cmd) {
        fprintf(stderr, "%s: unknown command '%s'\n", prog, argv[cmd_index]);
        fprintf(stderr, "Available commands:\n");
        for (size_t i = 0; i < p->cmd_count; i++)
            fprintf(stderr, "  %s\n", p->cmds[i]->name);
        return 1;
    }

    size_t cmd_pos = positional_count(cmd->fields, cmd->field_count);
    void *args = calloc(1, cmd->args_size);
    bool *consumed = calloc((size_t)argc, sizeof(bool));
    if (!args || !consumed) {
        fprintf(stderr, "%s: out of memory\n", prog);
        free(args);
        free(consumed);
        return 1;
    }

    /* apply flag defaults */
    for (size_t i = 0; i < p->global_field_count; i++)
        if (p->global_fields[i].is_flag)
            write_value(&p->global_fields[i], p->global_fields[i].def, args);
    for (size_t i = 0; i < cmd->field_count; i++)
        if (cmd->fields[i].is_flag)
            write_value(&cmd->fields[i], cmd->fields[i].def, args);

    /* flags: -w VALUE or -w=VALUE, accepted anywhere */
    for (int i = 1; i < argc; i++) {
        if (i == cmd_index || consumed[i] || !is_flag_token(argv[i]))
            continue;
        const char *body = argv[i] + 1;
        const char *eq = strchr(body, '=');
        size_t len = eq ? (size_t)(eq - body) : strlen(body);
        const arg_field *field = find_flag(p->global_fields, p->global_field_count,
                                           cmd->fields, cmd->field_count,
                                           body, len);
        if (!field) {
            fprintf(stderr, "%s: %s: unknown flag '%.*s'\n", prog, cmd->name,
                    (int)len, body);
            free(consumed);
            free(args);
            return 1;
        }

        const char *value;
        if (eq) {
            value = eq + 1;
        } else {
            if (i + 1 >= argc || consumed[i + 1] || is_flag_token(argv[i + 1])) {
                fprintf(stderr, "%s: %s: missing value for '-%s'\n",
                        prog, cmd->name, field->name);
                free(consumed);
                free(args);
                return 1;
            }
            value = argv[++i];
            consumed[i] = true;
        }

        arg_value parsed;
        if (!parse_value(field, value, &parsed, prog, cmd)) {
            free(consumed);
            free(args);
            return 1;
        }
        write_value(field, parsed, args);
    }

    /* positional values, in declaration order */
    size_t gi = 0, ci = 0;
    for (int i = 1; i < argc; i++) {
        if (i == cmd_index || consumed[i] || is_flag_token(argv[i]))
            continue;
        const arg_field *field;
        if (gi < global_pos) {
            field = nth_positional(p->global_fields, p->global_field_count, gi);
            gi++;
        } else if (ci < cmd_pos) {
            field = nth_positional(cmd->fields, cmd->field_count, ci);
            ci++;
        } else {
            fprintf(stderr, "%s: %s: unexpected argument '%s'\n", prog,
                    cmd->name, argv[i]);
            print_usage(stderr, prog, p, cmd);
            free(consumed);
            free(args);
            return 1;
        }
        arg_value parsed;
        if (!parse_value(field, argv[i], &parsed, prog, cmd)) {
            free(consumed);
            free(args);
            return 1;
        }
        write_value(field, parsed, args);
    }

    if (gi < global_pos) {
        fprintf(stderr, "%s: %s: missing argument '%s'\n", prog, cmd->name,
                nth_positional(p->global_fields, p->global_field_count, gi)->name);
        print_usage(stderr, prog, p, cmd);
        free(consumed);
        free(args);
        return 1;
    }
    if (ci < cmd_pos) {
        fprintf(stderr, "%s: %s: missing argument '%s'\n", prog, cmd->name,
                nth_positional(cmd->fields, cmd->field_count, ci)->name);
        print_usage(stderr, prog, p, cmd);
        free(consumed);
        free(args);
        return 1;
    }

    cmd->dispatch(args);
    free(consumed);
    free(args);
    return 0;
}
