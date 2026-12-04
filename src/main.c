#include "argparse.h"
#include "bmp.h"
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ARGPARSER0("Tiny command line demo for the argparse framework.",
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
    BMPFile *f;
    int      err = open_bmp_file(a->file, true, &f);
    if (err) {
        fprintf(stderr, "%s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }

    printf("File size:          %u bytes\n", f->file_header.file_size);
    printf("Data offset:        %u\n", f->file_header.offset);
    printf("Header size:        %u\n", f->info_header.header_size);
    printf("Width x height:     %d x %d\n", f->info_header.width, f->info_header.height);
    printf("Bits per pixel:     %u\n", f->info_header.color_depth);
    printf("Pixel per meter:    %d, %d\n", f->info_header.x_ppm, f->info_header.y_ppm);
    printf("Compression:        %u\n", f->info_header.compression);
    printf("Colors Used:        %u\n", f->info_header.colors_used);

    int     color_depth = f->info_header.color_depth;
    int     width = f->info_header.width;
    int32_t bytes_per_row = (((color_depth * width) / 32) + (color_depth % width != 0)) * 4;
    printf("Stride:             %u\n", bytes_per_row);

    print_ansi_image(f);
    close_bmp_file(f);
}

void cmd_resize(resize_args *a) { printf("resize: %s -> %dx%d\n", a->input, a->width, a->height); }
