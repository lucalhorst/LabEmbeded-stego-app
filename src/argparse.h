#ifndef ARGPARSE_H
#define ARGPARSE_H

#include <stdbool.h>
#include <stddef.h>

/* Usage:
 *
 *   ARGPARSER("my tool",
 *       (ARGS(verbose, bool, "be verbose")),
 *       CMD(info, "show info", cmd_info,
 *           (ARGS(file, string, "input file"),
 *            ARGS(raw,  bool,   NULL))));
 *
 *   void cmd_info(info_args *a) { ... }
 *
 * Use ARGPARSER0 when there are no global arguments:
 *
 *   ARGPARSER0("my tool",
 *       CMD(info, "show info", cmd_info, (ARGS(file, string, "input file"))));
 *
 * Command line: tool <global args...> <command> <command args...>
 * --help [command] and <command> --help are generated automatically.
 * ARGS needs all three parameters; pass NULL for an empty description.
 */

/* ------------------------------------------------------------------ */
/* Runtime types                                                        */
/* ------------------------------------------------------------------ */

typedef enum { ARG_STRING, ARG_BOOL, ARG_INT } arg_type;

typedef union {
    const char *s;
    bool        b;
    int         i;
} arg_value; /* used for defaults only (all DSL args are required) */

typedef struct {
    const char *name; /* field name, used in errors and help */
    arg_type    type;
    size_t      offset; /* offsetof into the generated args struct */
    const char *help;   /* NULL when no description was given */
} arg_field;

typedef struct {
    const char      *name;
    const char      *help;
    const arg_field *fields;
    size_t           field_count;
    size_t           args_size;
    void (*dispatch)(void *);
} arg_cmd;

typedef struct {
    const char           *description;
    const arg_field      *global_fields;
    size_t                global_field_count;
    const arg_cmd *const *cmds;
    size_t                cmd_count;
} arg_parser;

int argparser_run(int argc, char **argv, const arg_parser *parser);

/* ------------------------------------------------------------------ */
/* Preprocessor helpers                                                 */
/* ------------------------------------------------------------------ */

#define AP_CAT(a, b) AP_CAT_I(a, b)
#define AP_CAT_I(a, b) a##b
#define AP_UNPAREN(...) __VA_ARGS__

#define AP_NARG(...)                                                                               \
    AP_NARG_I(__VA_ARGS__, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0)
#define AP_NARG_I(_1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, _13, _14, _15, _16, N, ...) N

/* for each tuple; e is an optional extra argument passed through to M */
#define AP_FE_1(M, x) M(x)
#define AP_FE_2(M, x, ...) M(x) AP_FE_1(M, __VA_ARGS__)
#define AP_FE_3(M, x, ...) M(x) AP_FE_2(M, __VA_ARGS__)
#define AP_FE_4(M, x, ...) M(x) AP_FE_3(M, __VA_ARGS__)
#define AP_FE_5(M, x, ...) M(x) AP_FE_4(M, __VA_ARGS__)
#define AP_FE_6(M, x, ...) M(x) AP_FE_5(M, __VA_ARGS__)
#define AP_FE_7(M, x, ...) M(x) AP_FE_6(M, __VA_ARGS__)
#define AP_FE_8(M, x, ...) M(x) AP_FE_7(M, __VA_ARGS__)
#define AP_FE_9(M, x, ...) M(x) AP_FE_8(M, __VA_ARGS__)
#define AP_FE_10(M, x, ...) M(x) AP_FE_9(M, __VA_ARGS__)
#define AP_FE_11(M, x, ...) M(x) AP_FE_10(M, __VA_ARGS__)
#define AP_FE_12(M, x, ...) M(x) AP_FE_11(M, __VA_ARGS__)
#define AP_FE_13(M, x, ...) M(x) AP_FE_12(M, __VA_ARGS__)
#define AP_FE_14(M, x, ...) M(x) AP_FE_13(M, __VA_ARGS__)
#define AP_FE_15(M, x, ...) M(x) AP_FE_14(M, __VA_ARGS__)
#define AP_FE_16(M, x, ...) M(x) AP_FE_15(M, __VA_ARGS__)
#define AP_FE(M, ...) AP_CAT(AP_FE_, AP_NARG(__VA_ARGS__))(M, __VA_ARGS__)

/* clones: the outer FE/FEX is still disabled while its body expands */
#define AP_FE2_1(M, x) M(x)
#define AP_FE2_2(M, x, ...) M(x) AP_FE2_1(M, __VA_ARGS__)
#define AP_FE2_3(M, x, ...) M(x) AP_FE2_2(M, __VA_ARGS__)
#define AP_FE2_4(M, x, ...) M(x) AP_FE2_3(M, __VA_ARGS__)
#define AP_FE2_5(M, x, ...) M(x) AP_FE2_4(M, __VA_ARGS__)
#define AP_FE2_6(M, x, ...) M(x) AP_FE2_5(M, __VA_ARGS__)
#define AP_FE2_7(M, x, ...) M(x) AP_FE2_6(M, __VA_ARGS__)
#define AP_FE2_8(M, x, ...) M(x) AP_FE2_7(M, __VA_ARGS__)
#define AP_FE2_9(M, x, ...) M(x) AP_FE2_8(M, __VA_ARGS__)
#define AP_FE2_10(M, x, ...) M(x) AP_FE2_9(M, __VA_ARGS__)
#define AP_FE2_11(M, x, ...) M(x) AP_FE2_10(M, __VA_ARGS__)
#define AP_FE2_12(M, x, ...) M(x) AP_FE2_11(M, __VA_ARGS__)
#define AP_FE2_13(M, x, ...) M(x) AP_FE2_12(M, __VA_ARGS__)
#define AP_FE2_14(M, x, ...) M(x) AP_FE2_13(M, __VA_ARGS__)
#define AP_FE2_15(M, x, ...) M(x) AP_FE2_14(M, __VA_ARGS__)
#define AP_FE2_16(M, x, ...) M(x) AP_FE2_15(M, __VA_ARGS__)
#define AP_FE2(M, ...) AP_CAT(AP_FE2_, AP_NARG(__VA_ARGS__))(M, __VA_ARGS__)

#define AP_FEX_1(M, e, x) M(e, x)
#define AP_FEX_2(M, e, x, ...) M(e, x) AP_FEX_1(M, e, __VA_ARGS__)
#define AP_FEX_3(M, e, x, ...) M(e, x) AP_FEX_2(M, e, __VA_ARGS__)
#define AP_FEX_4(M, e, x, ...) M(e, x) AP_FEX_3(M, e, __VA_ARGS__)
#define AP_FEX_5(M, e, x, ...) M(e, x) AP_FEX_4(M, e, __VA_ARGS__)
#define AP_FEX_6(M, e, x, ...) M(e, x) AP_FEX_5(M, e, __VA_ARGS__)
#define AP_FEX_7(M, e, x, ...) M(e, x) AP_FEX_6(M, e, __VA_ARGS__)
#define AP_FEX_8(M, e, x, ...) M(e, x) AP_FEX_7(M, e, __VA_ARGS__)
#define AP_FEX_9(M, e, x, ...) M(e, x) AP_FEX_8(M, e, __VA_ARGS__)
#define AP_FEX_10(M, e, x, ...) M(e, x) AP_FEX_9(M, e, __VA_ARGS__)
#define AP_FEX_11(M, e, x, ...) M(e, x) AP_FEX_10(M, e, __VA_ARGS__)
#define AP_FEX_12(M, e, x, ...) M(e, x) AP_FEX_11(M, e, __VA_ARGS__)
#define AP_FEX_13(M, e, x, ...) M(e, x) AP_FEX_12(M, e, __VA_ARGS__)
#define AP_FEX_14(M, e, x, ...) M(e, x) AP_FEX_13(M, e, __VA_ARGS__)
#define AP_FEX_15(M, e, x, ...) M(e, x) AP_FEX_14(M, e, __VA_ARGS__)
#define AP_FEX_16(M, e, x, ...) M(e, x) AP_FEX_15(M, e, __VA_ARGS__)
#define AP_FEX(M, e, ...) AP_CAT(AP_FEX_, AP_NARG(__VA_ARGS__))(M, e, __VA_ARGS__)

#define AP_FEX2_1(M, e, x) M(e, x)
#define AP_FEX2_2(M, e, x, ...) M(e, x) AP_FEX2_1(M, e, __VA_ARGS__)
#define AP_FEX2_3(M, e, x, ...) M(e, x) AP_FEX2_2(M, e, __VA_ARGS__)
#define AP_FEX2_4(M, e, x, ...) M(e, x) AP_FEX2_3(M, e, __VA_ARGS__)
#define AP_FEX2_5(M, e, x, ...) M(e, x) AP_FEX2_4(M, e, __VA_ARGS__)
#define AP_FEX2_6(M, e, x, ...) M(e, x) AP_FEX2_5(M, e, __VA_ARGS__)
#define AP_FEX2_7(M, e, x, ...) M(e, x) AP_FEX2_6(M, e, __VA_ARGS__)
#define AP_FEX2_8(M, e, x, ...) M(e, x) AP_FEX2_7(M, e, __VA_ARGS__)
#define AP_FEX2_9(M, e, x, ...) M(e, x) AP_FEX2_8(M, e, __VA_ARGS__)
#define AP_FEX2_10(M, e, x, ...) M(e, x) AP_FEX2_9(M, e, __VA_ARGS__)
#define AP_FEX2_11(M, e, x, ...) M(e, x) AP_FEX2_10(M, e, __VA_ARGS__)
#define AP_FEX2_12(M, e, x, ...) M(e, x) AP_FEX2_11(M, e, __VA_ARGS__)
#define AP_FEX2_13(M, e, x, ...) M(e, x) AP_FEX2_12(M, e, __VA_ARGS__)
#define AP_FEX2_14(M, e, x, ...) M(e, x) AP_FEX2_13(M, e, __VA_ARGS__)
#define AP_FEX2_15(M, e, x, ...) M(e, x) AP_FEX2_14(M, e, __VA_ARGS__)
#define AP_FEX2_16(M, e, x, ...) M(e, x) AP_FEX2_15(M, e, __VA_ARGS__)
#define AP_FEX2(M, e, ...) AP_CAT(AP_FEX2_, AP_NARG(__VA_ARGS__))(M, e, __VA_ARGS__)

/* ------------------------------------------------------------------ */
/* DSL                                                                  */
/* ------------------------------------------------------------------ */

/* A field: (name, type, description). All fields are required.
 * The description is mandatory; pass NULL when there is none. */
#define ARGS(name, type, desc) (name, type, desc)

/* A command: (identifier, description, callback, (ARGS(...), ...)). */
#define CMD(name, desc, callback, fields) (name, desc, callback, fields)

/* <stdbool.h> defines bool as a macro for _Bool, so by the time the
 * preprocessor sees the field list the token may already be _Bool. */
#define AP_TYPE_string const char *
#define AP_TYPE_bool bool
#define AP_TYPE__Bool bool
#define AP_TYPE_int int

#define AP_KIND_string ARG_STRING
#define AP_KIND_bool ARG_BOOL
#define AP_KIND__Bool ARG_BOOL
#define AP_KIND_int ARG_INT

#define AP_EMIT_MEMBER(tup) AP_EMIT_MEMBER_I tup
#define AP_EMIT_MEMBER_I(name, type, desc) AP_TYPE_##type name;

#define AP_EMIT_DESC(S, tup) AP_EMIT_DESC_H(S, AP_UNPAREN tup)
#define AP_EMIT_DESC_H(S, ...) AP_EMIT_DESC_I(S, __VA_ARGS__)
#define AP_EMIT_DESC_I(S, name, type, desc) {#name, AP_KIND_##type, offsetof(S, name), desc},

#define AP_EMIT_REF(tup) AP_EMIT_REF_I tup
#define AP_EMIT_REF_I(name, ...) &name##_cmd,

/* Command with global fields prepended to its args struct and descriptors. */
#define AP_EMIT_CMD(gfields, tup) AP_EMIT_CMD_H(gfields, AP_UNPAREN tup)
#define AP_EMIT_CMD_H(gfields, ...) AP_EMIT_CMD_I(gfields, __VA_ARGS__)
#define AP_EMIT_CMD_I(gfields, name, desc, callback, fields)                                       \
    typedef struct {                                                                               \
        int _ap_pad;                                                                               \
        AP_FE2(AP_EMIT_MEMBER, AP_UNPAREN gfields)                                                 \
        AP_FE2(AP_EMIT_MEMBER, AP_UNPAREN fields)                                                  \
    } name##_args;                                                                                 \
    static const arg_field name##_fields[] = {                                                     \
        AP_FEX2(AP_EMIT_DESC, name##_args, AP_UNPAREN fields){NULL, ARG_STRING, 0, NULL}};         \
    void                 callback(name##_args *);                                                  \
    static void          name##_adapter(void *p) { callback((name##_args *)p); }                   \
    static const arg_cmd name##_cmd = {#name,                                                      \
                                       desc,                                                       \
                                       name##_fields,                                              \
                                       sizeof(name##_fields) / sizeof(name##_fields[0]) - 1,       \
                                       sizeof(name##_args),                                        \
                                       name##_adapter};

/* Command without global fields. */
#define AP_EMIT_CMD0(tup) AP_EMIT_CMD0_H(AP_UNPAREN tup)
#define AP_EMIT_CMD0_H(...) AP_EMIT_CMD0_I(__VA_ARGS__)
#define AP_EMIT_CMD0_I(name, desc, callback, fields)                                               \
    typedef struct {                                                                               \
        int _ap_pad;                                                                               \
        AP_FE2(AP_EMIT_MEMBER, AP_UNPAREN fields)                                                  \
    } name##_args;                                                                                 \
    static const arg_field name##_fields[] = {                                                     \
        AP_FEX2(AP_EMIT_DESC, name##_args, AP_UNPAREN fields){NULL, ARG_STRING, 0, NULL}};         \
    void                 callback(name##_args *);                                                  \
    static void          name##_adapter(void *p) { callback((name##_args *)p); }                   \
    static const arg_cmd name##_cmd = {#name,                                                      \
                                       desc,                                                       \
                                       name##_fields,                                              \
                                       sizeof(name##_fields) / sizeof(name##_fields[0]) - 1,       \
                                       sizeof(name##_args),                                        \
                                       name##_adapter};

/* Shared tail: command table, parser object and generated main(). */
#define AP_ARGPARSER_TAIL(desc, ...)                                                               \
    static const arg_cmd *const argparser_cmds[] = {AP_FE(AP_EMIT_REF, __VA_ARGS__)};              \
    static const arg_parser     argparser_parser = {                                               \
        desc,                                                                                      \
        argparser_global_fields,                                                                   \
        sizeof(argparser_global_fields) / sizeof(argparser_global_fields[0]) - 1,                  \
        argparser_cmds,                                                                            \
        sizeof(argparser_cmds) / sizeof(argparser_cmds[0])};                                       \
    int main(int argc, char **argv) { return argparser_run(argc, argv, &argparser_parser); }

/* Field lists must be parenthesised: (ARGS(a, string, "..."), ...).
 * ARGPARSER requires at least one global field; ARGPARSER0 has none. */
#define ARGPARSER(desc, globals, ...)                                                              \
    typedef struct {                                                                               \
        int _ap_pad;                                                                               \
        AP_FE(AP_EMIT_MEMBER, AP_UNPAREN globals)                                                  \
    } argparser_global_args;                                                                       \
    static const arg_field argparser_global_fields[] = {                                           \
        AP_FEX(AP_EMIT_DESC,                                                                       \
               argparser_global_args,                                                              \
               AP_UNPAREN globals){NULL, ARG_STRING, 0, NULL}};                                    \
    AP_FEX(AP_EMIT_CMD, globals, __VA_ARGS__)                                                      \
    AP_ARGPARSER_TAIL(desc, __VA_ARGS__)

#define ARGPARSER0(desc, ...)                                                                      \
    typedef struct {                                                                               \
        int _ap_pad;                                                                               \
    } argparser_global_args;                                                                       \
    static const arg_field argparser_global_fields[] = {{NULL, ARG_STRING, 0, NULL}};              \
    AP_FE(AP_EMIT_CMD0, __VA_ARGS__)                                                               \
    AP_ARGPARSER_TAIL(desc, __VA_ARGS__)

#endif /* ARGPARSE_H */
