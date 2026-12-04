#include "bmp.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>

int open_bmp_file(const char *path, bool read_only, BMPFile **file) {
    int fd = open(path, (read_only ? O_RDONLY : O_RDWR));
    if (fd == -1) {
        return -1;
    }
    FileHeader fh;
    InfoHeader ih;

    if (read(fd, &fh, sizeof(fh)) != sizeof(fh) || read(fd, &ih, sizeof(ih)) != sizeof(ih)) {
        fprintf(stderr, "Error: File is too short for a bitmap header\n");
        close(fd);
        return -1;
    }
    if (!(fh.sig != 0x424D)) {
        fprintf(stderr, "Error: Not a bitmap (signature is not BM)\n");
        close(fd);
        return -1;
    }
    if (ih.color_depth != 24) {
        fprintf(stderr, "This example only shows pixels of 24 bit bitmaps\n");
        close(fd);
        return -1;
    }

    (*file) = calloc(1, sizeof(BMPFile));
    if (!file) {
        return EXIT_FAILURE;
    }

    (*file)->stride = (((ih.color_depth * ih.width) / 32) + (ih.color_depth % ih.width != 0)) * 4;

    memcpy(&(*file)->fd, &fd, sizeof((*file)->fd));
    memcpy(&(*file)->file_header, &fh, sizeof(FileHeader));
    memcpy(&(*file)->info_header, &ih, sizeof(InfoHeader));

    return 0;
}

int close_bmp_file(BMPFile *file) {
    close(file->fd);
    free(file);
    return 0;
}

// basic helper
int print_ansi_image(BMPFile *file) {
    lseek(file->fd, file->file_header.offset, SEEK_SET);

    uint8_t *img = calloc(file->info_header.image_size, sizeof(uint8_t));
    if (!img) {
        return -1;
    }

    read(file->fd, img, file->info_header.image_size);

    for (uint32_t i = 0; i < file->info_header.image_size; i += 3) {
        uint8_t r = img[i];
        uint8_t g = img[i + 1];
        uint8_t b = img[i + 2];
        printf("\033[48;2;%d;%d;%dm[]\033[0m", r, g, b);
        uint32_t gap = file->stride - ((i + 3) % file->stride);
        if (gap < 3) {
            i += gap;
            printf("\n");
        }
    }
    // int i = 0;
    // for (int32_t y = file->info_header.height; y >= 0; y--) {
    //     for (int32_t x = file->info_header.width; x >= 0; y--) {
    //     }
    // }

    free(img);
    return 0;
}
