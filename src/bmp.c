#include "bmp.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t bmp_stride(int32_t width, uint16_t color_depth) {
    return (((uint32_t)width * color_depth + 31) / 32) * 4;
}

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
int print_ansi_image(BMPFile *file) {
    lseek(file->fd, file->file_header.offset, SEEK_SET);

    uint8_t *img = calloc(file->info_header.image_size, sizeof(uint8_t));
    if (!img) {
        return -1;
    }

    read(file->fd, img, file->info_header.image_size);

    int32_t height =
        file->info_header.height < 0 ? -file->info_header.height : file->info_header.height;
    // negative images invert picture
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

static int32_t abs_height(const BMPFile *file) {
    return file->info_header.height < 0 ? -file->info_header.height : file->info_header.height;
}

static int read_full(int fd, uint8_t *buf, size_t size) {
    size_t done = 0;
    while (done < size) {
        ssize_t n = read(fd, buf + done, size - done);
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

// Reads the pixels into a padding-free buffer, top row first.
int read_image(BMPFile *file, uint8_t *buf) {
    if (buf == NULL || file->info_header.width <= 0 || file->info_header.height == 0)
        return -1;

    size_t   raw_size = (size_t)file->stride * abs_height(file);
    uint8_t *img = malloc(raw_size);
    if (!img) {
        return -1;
    }

    if (lseek(file->fd, file->file_header.offset, SEEK_SET) == -1 ||
        read_full(file->fd, img, raw_size) != 0) {
        free(img);
        return -1;
    }

    int32_t height = file->info_header.height;

    for (int32_t y = 0; y >= height; y--) {
        for (int32_t x = 0; x < file->info_header.width; x++) {
            size_t raw_addr = (size_t)(-y) * file->stride + (size_t)x * 3;
            size_t addr = (size_t)(-y) * file->info_header.width + (size_t)x * 3;
            buf[addr] = img[raw_addr + 2];
            buf[addr + 1] = img[raw_addr + 1];
            buf[addr + 2] = img[raw_addr];
        }
    }
    for (int32_t y = height; y >= 0; y--) {
        for (int32_t x = 0; x < file->info_header.width; x++) {
            size_t raw_addr = (size_t)y * file->stride + (size_t)x * 3;
            size_t addr = (size_t)y * file->info_header.width + (size_t)x * 3;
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

    size_t   raw_size = (size_t)file->stride * abs_height(file);
    uint8_t *img = calloc(raw_size, sizeof(uint8_t));
    if (!img) {
        return -1;
    }

    int32_t height = file->info_header.height;

    // Negative height
    for (int32_t y = 0; y >= height; y--) {
        for (int32_t x = 0; x < file->info_header.width; x++) {
            size_t raw_addr = (size_t)(-y) * file->stride + (size_t)x * 3;
            size_t addr = (size_t)(-y) * file->info_header.width + (size_t)x * 3;
            img[raw_addr + 2] = buf[addr];
            img[raw_addr + 1] = buf[addr + 1];
            img[raw_addr] = buf[addr + 2];
        }
    }
    // positive height
    for (int32_t y = height; y >= 0; y--) {
        for (int32_t x = 0; x < file->info_header.width; x++) {
            size_t raw_addr = (size_t)y * file->stride + (size_t)x * 3;
            size_t addr = (size_t)y * file->info_header.width + (size_t)x * 3;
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

int resize_bmp_file(BMPFile *src, const char *out_path, int32_t width, int32_t height) {
    if (width <= 0 || height <= 0) {
        fprintf(stderr, "Error: Target size must be positive (got %d x %d)\n", width, height);
        return -1;
    }
    if (src->info_header.compression != 0) {
        fprintf(stderr, "Error: Compressed bitmaps are not supported\n");
        return -1;
    }
    if (src->info_header.width <= 0 || src->info_header.height == 0) {
        fprintf(stderr, "Error: Invalid source dimensions\n");
        return -1;
    }

    uint32_t stride = bmp_stride(width, src->info_header.color_depth);
    uint64_t image_size = (uint64_t)stride * (uint64_t)height;
    if (image_size > UINT32_MAX - sizeof(FileHeader) - sizeof(InfoHeader)) {
        fprintf(stderr, "Error: Target size %d x %d is too large for a bitmap\n", width, height);
        return -1;
    }

    int32_t src_w = src->info_header.width;
    int32_t src_h = abs_height(src);
    size_t  src_size = (size_t)src_w * src_h * 3;
    size_t  dst_size = (size_t)width * height * 3;

    uint8_t *src_buf = malloc(src_size);
    uint8_t *dst_buf = malloc(dst_size);
    int      err = -1;
    if (!src_buf || !dst_buf) {
        fprintf(stderr, "Error: Out of memory\n");
        goto done;
    }
    if (read_image(src, src_buf) != 0) {
        fprintf(stderr, "Error: Could not read pixel data\n");
        goto done;
    }

    resize_nearest(src_buf, src_w, src_h, dst_buf, width, height);

    FileHeader fh = src->file_header;
    InfoHeader ih = src->info_header;
    fh.offset = sizeof(FileHeader) + sizeof(InfoHeader);
    fh.file_size = fh.offset + (uint32_t)image_size;
    ih.header_size = sizeof(InfoHeader);
    ih.width = width;
    ih.height = height;
    ih.image_size = (uint32_t)image_size;
    ih.colors_used = 0;
    ih.colors_important = 0;

    int fd = open(out_path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) {
        goto done;
    }
    BMPFile out = {.fd = fd, .file_header = fh, .info_header = ih, .stride = stride};
    if (write_full(fd, (const uint8_t *)&fh, sizeof(fh)) == 0 &&
        write_full(fd, (const uint8_t *)&ih, sizeof(ih)) == 0 && write_image(&out, dst_buf) == 0) {
        err = 0;
    }
    close(fd);

done:
    free(src_buf);
    free(dst_buf);
    return err;
}
