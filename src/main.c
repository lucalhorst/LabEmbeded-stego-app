#include "argparse.h"
#include "bmp.h"
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ARGPARSER0(
    "stego, a simple tool to hide images in images.",
    CMD(info,
        "show information about an image",
        cmd_info,
        (ARGS(file, string, "input image file"))),
    CMD(print, "print the image with ansi", cmd_print, (ARGS(file, string, "input image file"))),
    CMD(resize,
        "resize an image",
        cmd_resize,
        (ARGS(input, string, "input image file"),
         ARGS(output, string, "output image file"),
         ARGS(width, int, "new width in pixels"),
         ARGS(height, int, "new height in pixels"))),
    CMD(hide,
        "hide an image",
        cmd_hide,
        (ARGS(cover, string, "cover image file"),
         ARGS(secret, string, "hidden image file"),
         ARGS(output, string, "output image file"),
         FLAG(k, int, 1, "how many bits to use for hidden image"),
         FLAG(threashold, int, 128, "threashold for when a pixel is on when k=1"))),
    CMD(reduce,
        "reduce the color depth of an image",
        cmd_reduce,
        (ARGS(input, string, "input image file"),
         ARGS(output, string, "output image file"),
         FLAG(bits, int, 1, "bits per channel (1..4)"),
         FLAG(threashold, int, 128, "threashold for when a pixel is on when k=1"))),
    CMD(reverse,
        "reveal an image hidden with hide",
        cmd_reverse,
        (ARGS(stego, string, "stego image file"), ARGS(output, string, "output image file"))),
    CMD(reveal,
        "reveal an image hidden with hide",
        cmd_reveal,
        (ARGS(stego, string, "stego image file"), ARGS(output, string, "output image file"))));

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
    printf("Stride:             %u\n", f->stride);

    close_bmp_file(f);
}

void cmd_print(print_args *a) {

    BMPFile *f;
    int      err = open_bmp_file(a->file, true, &f);
    if (err) {
        fprintf(stderr, "%s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }

    print_ansi_image(f);
    close_bmp_file(f);
}

void cmd_resize(resize_args *a) {
    BMPFile *f;
    if (open_bmp_file(a->input, true, &f)) {
        fprintf(stderr, "Error: Could not open %s\n", a->input);
        exit(EXIT_FAILURE);
    }

    int err = resize_bmp_file(f, a->output, a->width, a->height);
    close_bmp_file(f);
    if (err) {
        exit(EXIT_FAILURE);
    }
}

void cmd_hide(hide_args *a) {
    if (a->k > 4 || a->k < 1) {
        fprintf(stderr, "Bad value for k: %d. Must be 0<k<=4\n", a->k);
        exit(EXIT_FAILURE);
    }

    BMPFile *cover;
    BMPFile *secret;
    int      err;
    err = open_bmp_file(a->cover, true, &cover);
    if (err) {
        fprintf(stderr, "%s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    err = open_bmp_file(a->secret, true, &secret);
    if (err) {
        fprintf(stderr, "%s\n", strerror(errno));
        close_bmp_file(cover);
        exit(EXIT_FAILURE);
    }

    err = hide_bmp(cover, secret, a->output, a->k, a->threashold);
    close_bmp_file(secret);
    close_bmp_file(cover);

    if (err) {
        exit(EXIT_FAILURE);
    }
}

void cmd_reveal(reveal_args *a) {
    BMPFile *f;
    if (open_bmp_file(a->stego, true, &f)) {
        fprintf(stderr, "Error: Could not open %s\n", a->stego);
        exit(EXIT_FAILURE);
    }
    int err = reveal_bmp(f, a->output);
    close_bmp_file(f);
    if (err) {
        exit(EXIT_FAILURE);
    }
}

void cmd_reduce(reduce_args *a) {
    BMPFile *f;
    if (open_bmp_file(a->input, true, &f)) {
        fprintf(stderr, "Error: Could not open %s\n", a->input);
        exit(EXIT_FAILURE);
    }
    int err = reduce_bmp(f, a->output, a->bits, a->threashold);
    close_bmp_file(f);
    if (err) {
        exit(EXIT_FAILURE);
    }
}

void cmd_reverse(reverse_args *a) {
    BMPFile *f;
    if (open_bmp_file(a->stego, true, &f)) {
        fprintf(stderr, "Error: Could not open %s\n", a->stego);
        exit(EXIT_FAILURE);
    }
    int err = bit_reverse_bmp_file(f, a->output);
    close_bmp_file(f);
    if (err) {
        exit(EXIT_FAILURE);
    }
}
