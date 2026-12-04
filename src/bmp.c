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
        fprintf(stderr, "We only support 24bit Color\n");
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

    int32_t height =
        file->info_header.height < 0 ? -file->info_header.height : file->info_header.height;
    for (int32_t y = height; y >= 0; y--) {
        for (int32_t x = 0; x < file->info_header.width; x++) {
            uint8_t b = img[y * file->stride + x * 3];
            uint8_t g = img[y * file->stride + x * 3 + 1];
            uint8_t r = img[y * file->stride + x * 3 + 2];
            printf("\033[48;2;%d;%d;%dm[]\033[0m", r, g, b);
        }
        printf("\n");
    }

    free(img);
    return 0;
}

int read_image(BMPFile *file, uint8_t *buf) {
    if (buf == NULL)
        return -1;
    lseek(file->fd, file->file_header.offset, SEEK_SET);

    uint8_t *img = calloc(file->info_header.image_size, sizeof(uint8_t));
    if (!img) {
        return -1;
    }
    read(file->fd, img, file->info_header.image_size);

    int32_t height =
        file->info_header.height < 0 ? -file->info_header.height : file->info_header.height;
    for (int32_t y = height; y >= 0; y--) {
        for (int32_t x = 0; x < file->info_header.width; x++) {
            int raw_addr = y * file->stride + x * 3;
            int addr = y * file->info_header.width + x * 3;
            buf[addr] = img[raw_addr];
            buf[addr] = img[raw_addr + 1];
            buf[addr] = img[raw_addr + 2];
        }
    }
    free(img);
    return 0;
}

int write_image(BMPFile *file, uint8_t *buf) {
    lseek(file->fd, file->file_header.offset, SEEK_SET);

    int32_t height =
        file->info_header.height < 0 ? -file->info_header.height : file->info_header.height;

    uint8_t *img = calloc(file->info_header.image_size, sizeof(uint8_t));
    if (!img) {
        return -1;
    }
    for (int32_t y = height; y >= 0; y--) {
        for (int32_t x = 0; x < file->info_header.width; x++) {
            int raw_addr = y * file->stride + x * 3;
            int addr = y * file->info_header.width + x * 3;
            img[raw_addr] = buf[addr];
            img[raw_addr + 1] = buf[addr];
            img[raw_addr + 2] = buf[addr];
        }
    }
    write(file->fd, img, file->info_header.image_size);

    free(img);
    return 0;
}
