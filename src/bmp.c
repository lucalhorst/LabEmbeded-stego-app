#include "bmp.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef O_BINARY
#define O_BINARY 0
#endif

uint32_t bmp_stride(int32_t width, uint16_t color_depth) {
    return (((uint32_t)width * color_depth + 31) / 32) * 4;
}

int open_bmp_file(const char *path, bool read_only, BMPFile **file) {
    int fd = open(path, (read_only ? O_RDONLY : O_RDWR) | O_BINARY);
    if (fd == -1) {
        return -1;
    }
    FileHeader fh;
    InfoHeader ih;

    int fh_r = read(fd, &fh, sizeof(fh));
    int ih_r = read(fd, &ih, sizeof(ih));

    // printf("DEBUG: %d, %d; %d, %d\n", fh_r, ih_r, (int)sizeof(fh), (int)sizeof(ih));

    if (fh_r != sizeof(fh) || ih_r != sizeof(ih)) {
        fprintf(stderr, "Error: File is too short for a bitmap header\n");
        close(fd);
        return -1;
    }
    if (fh.sig != 0x4D42) {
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

    (*file)->stride = bmp_stride(ih.width, ih.color_depth);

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
static int32_t abs_height(const BMPFile *file) {
    return file->info_header.height < 0 ? -file->info_header.height : file->info_header.height;
}

static void print_buf(uint8_t *buf, int width, int height) {

    for (int32_t y = 0; y < height; y++) {
        for (int32_t x = 0; x < width; x++) {
            size_t addr = ((size_t)y * width + x) * 3;

            uint8_t r = buf[addr];
            uint8_t g = buf[addr + 1];
            uint8_t b = buf[addr + 2];

            // printf("\033[48;2;%d;%d;%dm[%d,%d,%d]\033[0m", r, g, b, r, g, b);
            printf("\033[48;2;%d;%d;%dm[]\033[0m", r, g, b);
        }
        printf("\n");
    }
}

int print_ansi_image(BMPFile *file) {
    int32_t width = file->info_header.width;
    int32_t height = abs_height(file);

    uint8_t *img = malloc((size_t)width * height * 3);
    if (!img) {
        return -1;
    }

    if (read_image(file, img) != 0) {
        free(img);
        return -1;
    }
    print_buf(img, width, height);

    free(img);
    return 0;
}

static int read_full(int fd, uint8_t *buf, size_t size) {
    size_t done = 0;
    while (done < size) {
        size_t n = read(fd, buf + done, size - done);
        if (n <= 0) {
            return -1;
        }
        done += (size_t)n;
    }
    return 0;
}

static int write_full(int fd, const uint8_t *buf, size_t size) {
    size_t done = 0;
    while (done < size) {
        size_t n = write(fd, buf + done, size - done);
        if (n <= 0) {
            return -1;
        }
        done += (size_t)n;
    }
    return 0;
}

void resize_nearest(const uint8_t *src,
                    int32_t        src_w,
                    int32_t        src_h,
                    uint8_t       *dst,
                    int32_t        dst_w,
                    int32_t        dst_h) {
    for (int32_t zy = 0; zy < dst_h; zy++) {
        int64_t qy = (int64_t)zy * src_h / dst_h;

        for (int32_t zx = 0; zx < dst_w; zx++) {
            int64_t qx = (int64_t)zx * src_w / dst_w;

            memcpy(dst + ((size_t)zy * dst_w + zx) * 3, src + ((size_t)qy * src_w + qx) * 3, 3);
        }
    }
}

// Reads the pixels into a padding-free buffer, top row first.
int read_image(BMPFile *file, uint8_t *buf) {
    if (buf == NULL || file->info_header.width <= 0 || file->info_header.height == 0)
        return -1;

    int32_t  height = abs_height(file);
    bool     top_down = file->info_header.height < 0;
    size_t   raw_size = (size_t)file->stride * height;
    uint8_t *img = malloc(raw_size);
    if (!img) {
        return -1;
    }

    if (lseek(file->fd, file->file_header.offset, SEEK_SET) == -1 ||
        read_full(file->fd, img, raw_size) != 0) {
        free(img);
        return -1;
    }

    for (int32_t y = 0; y < height; y++) {
        int32_t file_row = top_down ? y : height - 1 - y;
        for (int32_t x = 0; x < file->info_header.width; x++) {
            size_t raw_addr = (size_t)file_row * file->stride + (size_t)x * 3;
            size_t addr = ((size_t)y * file->info_header.width + x) * 3;
            buf[addr] = img[raw_addr + 2];
            buf[addr + 1] = img[raw_addr + 1];
            buf[addr + 2] = img[raw_addr];
        }
    }
    free(img);
    return 0;
}

// Writes a padding-free, top-row-first buffer back using the file's own header values.
int write_image(BMPFile *file, uint8_t *buf) {
    if (buf == NULL || file->info_header.width <= 0 || file->info_header.height == 0)
        return -1;

    int32_t  height = abs_height(file);
    bool     top_down = file->info_header.height < 0;
    size_t   raw_size = (size_t)file->stride * height;
    uint8_t *img = calloc(raw_size, sizeof(uint8_t));
    if (!img) {
        return -1;
    }

    for (int32_t y = 0; y < height; y++) {
        int32_t file_row = top_down ? y : height - 1 - y;
        for (int32_t x = 0; x < file->info_header.width; x++) {
            size_t raw_addr = (size_t)file_row * file->stride + (size_t)x * 3;
            size_t addr = ((size_t)y * file->info_header.width + x) * 3;
            img[raw_addr + 2] = buf[addr];
            img[raw_addr + 1] = buf[addr + 1];
            img[raw_addr] = buf[addr + 2];
        }
    }

    int err = lseek(file->fd, file->file_header.offset, SEEK_SET) == -1 ||
              write_full(file->fd, img, raw_size) != 0;
    free(img);
    return err ? -1 : 0;
}

int resize_bmp_file(BMPFile *src, const char *out_path, int32_t width, int32_t height) {
    if (width <= 0 || height <= 0) {
        fprintf(stderr, "Error: Target dimensions must be positive\n");
        return -1;
    }

    if (src->info_header.compression != 0 || src->info_header.color_depth != 24) {
        fprintf(stderr, "Error: Only uncompressed 24-bit bitmaps are supported\n");
        return -1;
    }

    if (src->info_header.width <= 0 || src->info_header.height == 0 ||
        src->info_header.height == INT32_MIN) {
        fprintf(stderr, "Error: Invalid source dimensions\n");
        return -1;
    }

    int32_t src_w = src->info_header.width;
    int32_t src_h = abs_height(src);
    bool    top_down = src->info_header.height < 0;

    uint64_t stride = ((uint64_t)width * 3 + 3) & ~UINT64_C(3);
    uint64_t image_size = stride * height;
    uint64_t header_size = sizeof(FileHeader) + sizeof(InfoHeader);

    if (image_size > (UINT32_MAX - header_size) || image_size > SIZE_MAX) {
        fprintf(stderr, "Error: Target bitmap is too large\n");
        return -1;
    }

    uint64_t src_size = (uint64_t)src_w * src_h * 3;
    uint64_t dst_size = (uint64_t)width * height * 3;

    if (src_size > SIZE_MAX || (uint64_t)src->stride * src_h > SIZE_MAX) {
        fprintf(stderr, "Error: Source bitmap is too large\n");
        return -1;
    }

    uint8_t *src_buf = malloc((size_t)src_size);
    if (!src_buf) {
        fprintf(stderr, "Error: Out of memory\n");
        return -1;
    }

    if (read_image(src, src_buf) != 0) {
        fprintf(stderr, "Error: Could not read pixel data\n");
        free(src_buf);
        return -1;
    }

    uint8_t *dst_buf = malloc((size_t)dst_size);
    if (!dst_buf) {
        fprintf(stderr, "Error: Out of memory\n");
        free(src_buf);
        return -1;
    }

    resize_nearest(src_buf, src_w, src_h, dst_buf, width, height);
    free(src_buf);

    FileHeader fh = src->file_header;
    InfoHeader ih = src->info_header;

    fh.offset = (uint32_t)header_size;
    fh.file_size = fh.offset + (uint32_t)image_size;

    ih.header_size = sizeof(InfoHeader);
    ih.width = width;
    ih.height = top_down ? -height : height;
    ih.image_size = (uint32_t)image_size;
    ih.colors_used = 0;
    ih.colors_important = 0;

    int fd = open(out_path, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0644);
    if (fd == -1) {
        perror("Error opening output file");
        free(dst_buf);
        return -1;
    }

    BMPFile out = {.fd = fd, .file_header = fh, .info_header = ih, .stride = (uint32_t)stride};

    int err = write_full(fd, (const uint8_t *)&fh, sizeof(fh)) != 0 ||
              write_full(fd, (const uint8_t *)&ih, sizeof(ih)) != 0 ||
              write_image(&out, dst_buf) != 0;

    free(dst_buf);

    if (close(fd) != 0)
        err = 1;

    return err ? -1 : 0;
}

int hide_bmp(BMPFile *cover, BMPFile *secret, const char *out_path, int k) {
    if (!out_path) {
        fprintf(stderr, "Error: output path must be set\n");
        return -1;
    }
    if (!cover || !secret) {
        fprintf(stderr, "Error: both bmp files must be set\n");
        return -1;
    }
    if (k < 1 && k >= 8) {
        fprintf(stderr, "Error: k must be >=1 and <8\n");
        return -1;
    }

    int32_t cover_w = cover->info_header.width;
    int32_t cover_h = abs_height(cover);
    bool    cover_top_down = cover->info_header.height < 0;

    int32_t secret_w = secret->info_header.width;
    int32_t secret_h = abs_height(secret);
    // bool    secret_top_down = secret->info_header.height < 0;

    uint64_t cover_size = (uint64_t)cover_w * cover_h * 3;

    if (cover_size > SIZE_MAX || (uint64_t)cover->stride * cover_h > SIZE_MAX) {
        fprintf(stderr, "Error: Source bitmap is too large\n");
        return -1;
    }

    uint8_t *cover_buf = malloc((size_t)cover_size);
    if (!cover_buf) {
        fprintf(stderr, "Error: Out of memory\n");
        return -1;
    }

    if (read_image(cover, cover_buf) != 0) {
        fprintf(stderr, "Error: Could not read pixel data\n");
        free(cover_buf);
        return -1;
    }

    uint8_t *secret_target_buf = malloc((size_t)cover_size);
    if (!secret_target_buf) {
        fprintf(stderr, "Error: Out of memory\n");
        free(secret_target_buf);
        return -1;
    }

    if (cover->info_header.width != secret->info_header.width ||
        cover->info_header.height != secret->info_header.height) {

        uint64_t secret_size = (uint64_t)secret_w * secret_h * 3;
        uint8_t *secret_buf = malloc((size_t)secret_size);
        if (!secret_buf) {
            fprintf(stderr, "Error: Out of memory\n");
            free(secret_buf);
            return -1;
        }

        if (read_image(secret, secret_buf) != 0) {
            fprintf(stderr, "Error: Could not read pixel data\n");
            free(secret_buf);
            return -1;
        }
        resize_nearest(secret_buf, secret_w, secret_h, secret_target_buf, cover_w, cover_h);

        free(secret_buf);
    }

    uint8_t mask = (0b1 << k) - 1;
    for (int y = 0; y < cover_h; y++) {
        for (int x = 0; x < cover_w; x++) {
            int addr = (y * cover_w + x) * 3;
            int r = (secret_target_buf[addr] >> (8 - k)) | (cover_buf[addr] & ~mask);
            int b = (secret_target_buf[addr + 1] >> (8 - k)) | (cover_buf[addr + 1] & ~mask);
            int g = (secret_target_buf[addr + 2] >> (8 - k)) | (cover_buf[addr + 2] & ~mask);

            secret_target_buf[addr] = r;
            secret_target_buf[addr + 1] = b;
            secret_target_buf[addr + 2] = g;
        }
    }
    free(cover_buf);

    FileHeader fh = cover->file_header;
    InfoHeader ih = cover->info_header;

    fh.hidden_sig[0] = 'S';
    fh.hidden_sig[1] = 'G';
    fh.k = k;

    ih.header_size = sizeof(InfoHeader);
    ih.height = cover_top_down ? -cover_h : cover_h;

    int fd = open(out_path, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0644);
    if (fd == -1) {
        perror("Error opening output file");
        free(secret_target_buf);
        return -1;
    }

    BMPFile out = {.fd = fd,
                   .file_header = fh,
                   .info_header = ih,
                   .stride = (uint32_t)cover->stride};

    int err = write_full(fd, (const uint8_t *)&fh, sizeof(fh)) != 0 ||
              write_full(fd, (const uint8_t *)&ih, sizeof(ih)) != 0 ||
              write_image(&out, secret_target_buf) != 0;

    free(secret_target_buf);

    if (close(fd) != 0)
        err = 1;

    return err ? -1 : 0;
}
