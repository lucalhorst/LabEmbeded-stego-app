#include "argparse.h"

#include <stdio.h>

ARGPARSER("Tiny command line demo for the argparse framework.",
          (ARGS(verbose, bool, "enable verbose output")),
          CMD(info,
              "show information about an image",
              cmd_info,
              (ARGS(file, string, "input image file"))),
          CMD(resize,
              "resize an image",
              cmd_resize,
              (ARGS(input, string, "input image file"),
               ARGS(width, int, "new width in pixels"),
               ARGS(height, int, "new height in pixels"))));

void cmd_info(info_args *a) {
    printf("info: %s (verbose=%s)\n", a->file, a->verbose ? "yes" : "no");
}

void cmd_resize(resize_args *a) {
    printf("resize: %s -> %dx%d (verbose=%s)\n",
           a->input,
           a->width,
           a->height,
           a->verbose ? "yes" : "no");
}
