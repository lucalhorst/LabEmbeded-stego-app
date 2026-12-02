#include "argparse.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *type_name(arg_type type) {
    switch (type) {
    case ARG_STRING:
        return "string";
    case ARG_BOOL:
        return "bool";
    case ARG_INT:
        return "int";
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

static bool is_help(const char *s) { return strcmp(s, "--help") == 0 || strcmp(s, "-h") == 0; }

static void print_fields(FILE *out, const arg_field *fields, size_t count) {
    for (size_t i = 0; i < count; i++) {
        fprintf(out, "  %-16s %-7s", fields[i].name, type_name(fields[i].type));
        if (fields[i].help)
            fprintf(out, "  %s", fields[i].help);
        fputc('\n', out);
    }
}

static void print_usage(FILE *out, const char *prog, const arg_parser *p, const arg_cmd *cmd) {
    fprintf(out, "Usage: %s", prog);
    for (size_t i = 0; i < p->global_field_count; i++)
        fprintf(out, " <%s>", p->global_fields[i].name);
    if (cmd) {
        fprintf(out, " %s", cmd->name);
        for (size_t i = 0; i < cmd->field_count; i++)
            fprintf(out, " <%s>", cmd->fields[i].name);
    } else {
        fprintf(out, " <command> [args...]");
    }
    fputc('\n', out);
}

static void print_global_help(const char *prog, const arg_parser *p) {
    print_usage(stdout, prog, p, NULL);
    if (p->description)
        printf("\n%s\n", p->description);

    if (p->global_field_count) {
        printf("\nGlobal arguments:\n");
        print_fields(stdout, p->global_fields, p->global_field_count);
    }

    printf("\nCommands:\n");
    for (size_t i = 0; i < p->cmd_count; i++)
        printf("  %-16s %s\n", p->cmds[i]->name, p->cmds[i]->help ? p->cmds[i]->help : "");

    printf("\nUse '%s --help <command>' for command-specific help.\n", prog);
}

static void print_command_help(const char *prog, const arg_parser *p, const arg_cmd *cmd) {
    print_usage(stdout, prog, p, cmd);
    if (cmd->help)
        printf("\n%s\n", cmd->help);

    if (p->global_field_count) {
        printf("\nGlobal arguments:\n");
        print_fields(stdout, p->global_fields, p->global_field_count);
    }

    printf("\nArguments:\n");
    print_fields(stdout, cmd->fields, cmd->field_count);
}

static const arg_cmd *find_command(const arg_parser *p, const char *name) {
    for (size_t i = 0; i < p->cmd_count; i++)
        if (strcmp(p->cmds[i]->name, name) == 0)
            return p->cmds[i];
    return NULL;
}

static bool store_value(const arg_field *field,
                        const char      *token,
                        void            *base,
                        const char      *prog,
                        const arg_cmd   *cmd) {
    void *dst = (char *)base + field->offset;

    switch (field->type) {
    case ARG_STRING:
        *(const char **)dst = token;
        return true;

    case ARG_BOOL:
        if (same_word(token, "true") || same_word(token, "yes") || strcmp(token, "1") == 0) {
            *(bool *)dst = true;
            return true;
        }
        if (same_word(token, "false") || same_word(token, "no") || strcmp(token, "0") == 0) {
            *(bool *)dst = false;
            return true;
        }
        break;

    case ARG_INT: {
        char *end = NULL;
        errno = 0;
        long value = strtol(token, &end, 10);
        if (token[0] != '\0' && end != token && *end == '\0' && errno != ERANGE &&
            value >= INT_MIN && value <= INT_MAX) {
            *(int *)dst = (int)value;
            return true;
        }
        break;
    }
    }

    fprintf(stderr,
            "%s: %s: invalid value for '%s': '%s' (expected %s)\n",
            prog,
            cmd ? cmd->name : "global args",
            field->name,
            token,
            type_name(field->type));
    return false;
}

int argparser_run(int argc, char **argv, const arg_parser *p) {
    const char *prog = (argc > 0 && argv[0]) ? argv[0] : "stego";

    /* --help [command] */
    if (argc < 2 || is_help(argv[1])) {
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

    size_t global_count = p->global_field_count;
    if ((size_t)(argc - 1) < global_count) {
        fprintf(stderr,
                "%s: missing global argument '%s'\n",
                prog,
                p->global_fields[argc - 1].name);
        print_usage(stderr, prog, p, NULL);
        return 1;
    }

    size_t cmd_index = 1 + global_count;
    if ((size_t)argc <= cmd_index) {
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

    /* also allow: stego <globals> <command> --help */
    for (size_t i = cmd_index + 1; i < (size_t)argc; i++) {
        if (is_help(argv[i])) {
            print_command_help(prog, p, cmd);
            return 0;
        }
    }

    size_t expected = 1 + global_count + 1 + cmd->field_count;
    if ((size_t)argc < expected) {
        size_t got = (size_t)argc - cmd_index - 1;
        fprintf(stderr, "%s: %s: missing argument '%s'\n", prog, cmd->name, cmd->fields[got].name);
        print_usage(stderr, prog, p, cmd);
        return 1;
    }
    if ((size_t)argc > expected) {
        fprintf(stderr, "%s: %s: unexpected argument '%s'\n", prog, cmd->name, argv[expected]);
        print_usage(stderr, prog, p, cmd);
        return 1;
    }

    void *args = calloc(1, cmd->args_size);
    if (!args) {
        fprintf(stderr, "%s: out of memory\n", prog);
        return 1;
    }

    for (size_t i = 0; i < global_count; i++) {
        if (!store_value(&p->global_fields[i], argv[1 + i], args, prog, NULL)) {
            free(args);
            return 1;
        }
    }
    for (size_t i = 0; i < cmd->field_count; i++) {
        if (!store_value(&cmd->fields[i], argv[cmd_index + 1 + i], args, prog, cmd)) {
            free(args);
            return 1;
        }
    }

    cmd->dispatch(args);
    free(args);
    return 0;
}
