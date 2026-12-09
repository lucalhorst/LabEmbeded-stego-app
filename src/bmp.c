#include "bmp.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef O_BINARY
#define O_BINARY 0
#endif

uint8_t reverse_bits(uint8_t b) {
    b = (b >> 4) | (b << 4);
    b = ((b & 0b11001100) >> 2) | ((b & 0b00110011) << 2);
    return ((b & 0b10101010) >> 1) | ((b & 0b01010101) << 1);
}

uint32_t bmp_stride(int32_t width, uint16_t color_depth) {
    return (((uint32_t)width * color_depth + 31) / 32) * 4;
}

// static int write_file_header(BMPFile *f) { return 0; }
//
// static int create_24bit_bmp_file(const char *path,
//                                  int32_t     width,
//                                  int32_t     height,
//                                  uint16_t    planes,
//                                  int32_t     x_ppm,
//                                  int32_t     y_ppm,
//                                  BMPFile   **file) {
//
//     uint32_t file_size, image_size, offset, stride;
//     stride = bmp_stride(width, 24);
//     image_size = stride * height;
//     offset = sizeof(FileHeader) + sizeof(InfoHeader);
//     file_size = offset + image_size;
//
//     FileHeader fh = {.sig = 0x4D42, .file_size = file_size, .offset = offset};
//     InfoHeader ih;
//     ih.header_size = sizeof(InfoHeader);
//     ih.planes = 1;
//     ih.color_depth = 24;
//     ih.compression = 0;
//     ih.image_size = image_size;
//     ih.colors_used = 0;
//     ih.colors_important = 0;
//
//     int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0644);
//     if (fd == -1) {
//         perror("Error creating file");
//         return -1;
//     }
//
//     (*file) = calloc(1, sizeof(BMPFile));
//     if (!*file) {
//         close(fd);
//         return -1;
//     }
//
//     (*file)->stride = stride;
//
//     memcpy(&(*file)->fd, &fd, sizeof((*file)->fd));
//     memcpy(&(*file)->file_header, &fh, sizeof(FileHeader));
//     memcpy(&(*file)->info_header, &ih, sizeof(InfoHeader));
//
//     return 0;
// }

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
    if (!*file) {
        close(fd);
        return -1;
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

// Size in bytes of a padding-free, top-row-first RGB buffer for the given header.
static int rgb_buffer_size(const InfoHeader *ih, size_t *out) {
    if (!ih || ih->width <= 0 || ih->height == 0 || ih->height == INT32_MIN) {
        fprintf(stderr, "Error: Invalid source dimensions\n");
        return -1;
    }
    int64_t  h = ih->height < 0 ? -(int64_t)ih->height : (int64_t)ih->height;
    uint64_t size = (uint64_t)ih->width * (uint64_t)h * 3;
    if (size > SIZE_MAX) {
        fprintf(stderr, "Error: Bitmap is too large\n");
        return -1;
    }
    *out = (size_t)size;
    return 0;
}

static void print_buf(const uint8_t *buf, int32_t width, int32_t height) {

    for (int32_t y = 0; y < height; y++) {
        for (int32_t x = 0; x < width; x++) {
            size_t addr = ((size_t)y * width + x) * 3;

            uint8_t r = buf[addr];
            uint8_t g = buf[addr + 1];
            uint8_t b = buf[addr + 2];

            // printf("\033[48;2;%d;%d;%dm[%d,%d,%d]\033[0m", r, g, b, r, g, b);
            printf("\033[48;2;%d;%d;%dm[]\033[0m", r, g, b);
            // printf("\033[48;2;%d;%d;%dm#\033[0m", r, g, b);
        }
        printf("\n");
    }
}

int print_ansi_image(BMPFile *file) {
    size_t size;
    if (rgb_buffer_size(&file->info_header, &size) != 0) {
        return -1;
    }
    int32_t width = file->info_header.width;
    int32_t height = abs_height(file);

    uint8_t *img = malloc(size);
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

    // Resampling destroys any hidden image, so drop the hide_bmp marker.
    fh.hidden_sig[0] = 0;
    fh.hidden_sig[1] = 0;
    fh.k = 0;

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

int hide_bmp(BMPFile *cover, BMPFile *secret, const char *out_path, int k, uint8_t threshold) {
    if (!out_path) {
        fprintf(stderr, "Error: output path must be set\n");
        return -1;
    }
    if (!cover || !secret) {
        fprintf(stderr, "Error: both bmp files must be set\n");
        return -1;
    }
    if (k < 1 || k > 4) {
        fprintf(stderr, "Error: k must be in 1..4\n");
        return -1;
    }

    size_t cover_size, secret_size;
    if (rgb_buffer_size(&cover->info_header, &cover_size) != 0 ||
        rgb_buffer_size(&secret->info_header, &secret_size) != 0) {
        return -1;
    }

    int32_t cover_w = cover->info_header.width;
    int32_t cover_h = abs_height(cover);
    bool    cover_top_down = cover->info_header.height < 0;

    int32_t secret_w = secret->info_header.width;
    int32_t secret_h = abs_height(secret);

    if ((uint64_t)cover->stride * (uint64_t)cover_h > SIZE_MAX) {
        fprintf(stderr, "Error: Source bitmap is too large\n");
        return -1;
    }

    uint8_t *cover_buf = malloc(cover_size);
    uint8_t *secret_buf = malloc(secret_size);
    uint8_t *secret_target_buf = malloc(cover_size);
    if (!cover_buf || !secret_buf || !secret_target_buf) {
        fprintf(stderr, "Error: Out of memory\n");
        free(cover_buf);
        free(secret_buf);
        free(secret_target_buf);
        return -1;
    }

    if (read_image(cover, cover_buf) != 0 || read_image(secret, secret_buf) != 0) {
        fprintf(stderr, "Error: Could not read pixel data\n");
        free(cover_buf);
        free(secret_buf);
        free(secret_target_buf);
        return -1;
    }

    if (cover->info_header.width == secret->info_header.width &&
        cover->info_header.height == secret->info_header.height) {
        memcpy(secret_target_buf, secret_buf, secret_size);
    } else {
        resize_nearest(secret_buf, secret_w, secret_h, secret_target_buf, cover_w, cover_h);
    }
    free(secret_buf);

    uint8_t mask = (1u << k) - 1;
    uint8_t keep = (uint8_t)~mask;
    for (int32_t y = 0; y < cover_h; y++) {
        for (int32_t x = 0; x < cover_w; x++) {
            size_t  addr = ((size_t)y * (size_t)cover_w + (size_t)x) * 3;
            uint8_t hr, hg, hb;
            if (k == 1) {
                hr = secret_target_buf[addr] >= threshold ? 1 : 0;
                hg = secret_target_buf[addr + 1] >= threshold ? 1 : 0;
                hb = secret_target_buf[addr + 2] >= threshold ? 1 : 0;
            } else {
                hr = secret_target_buf[addr] >> (8 - k);
                hg = secret_target_buf[addr + 1] >> (8 - k);
                hb = secret_target_buf[addr + 2] >> (8 - k);
            }
            uint8_t r = (hr) | (cover_buf[addr] & keep);
            uint8_t g = (hg) | (cover_buf[addr + 1] & keep);
            uint8_t b = (hb) | (cover_buf[addr + 2] & keep);

            secret_target_buf[addr] = r;
            secret_target_buf[addr + 1] = g;
            secret_target_buf[addr + 2] = b;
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

// Writes rgb (top row first, 8 bit per channel) as k-bit reduced BMP.
static int
write_reduced(const InfoHeader *src_ih, const uint8_t *rgb, const char *out_path, int k) {
    if (!src_ih || !rgb || !out_path) {
        fprintf(stderr, "Error: input and output must be set\n");
        return -1;
    }
    if (k < 1 || k > 4) {
        fprintf(stderr, "Error: Bad value for bits: %d. Must be 1..4\n", k);
        return -1;
    }
    int32_t w = src_ih->width;
    if (w <= 0 || src_ih->height == 0 || src_ih->height == INT32_MIN) {
        fprintf(stderr, "Error: Invalid source dimensions\n");
        return -1;
    }
    bool     top_down = src_ih->height < 0;
    int32_t  h = top_down ? -src_ih->height : src_ih->height;
    uint16_t depth = k == 1 ? 4 : k == 2 ? 8 : 24;
    uint32_t colors = k == 1 ? 8 : k == 2 ? 64 : 0;
    if ((uint64_t)w * depth + 31 > UINT32_MAX) {
        fprintf(stderr, "Error: Bitmap is too large\n");
        return -1;
    }
    uint32_t stride = bmp_stride(w, depth);
    uint64_t offset = sizeof(FileHeader) + sizeof(InfoHeader) + (uint64_t)colors * 4;
    uint64_t image_size = (uint64_t)stride * (uint64_t)h;
    uint64_t file_size = offset + image_size;
    uint32_t levels = (1u << k) - 1;

    if (file_size > UINT32_MAX || image_size > SIZE_MAX) {
        fprintf(stderr, "Error: Bitmap is too large\n");
        return -1;
    }

    FileHeader fh = {.sig = 0x4D42, .file_size = (uint32_t)file_size, .offset = (uint32_t)offset};
    InfoHeader ih = *src_ih;
    ih.header_size = sizeof(InfoHeader);
    ih.planes = 1;
    ih.color_depth = depth;
    ih.compression = 0;
    ih.image_size = (uint32_t)image_size;
    ih.colors_used = colors;
    ih.colors_important = colors;

    size_t   total = (size_t)(file_size - sizeof(FileHeader) - sizeof(InfoHeader));
    uint8_t *out = calloc(total, 1);
    if (!out) {
        fprintf(stderr, "Error: Out of memory\n");
        return -1;
    }
    uint8_t *palette = out;
    uint8_t *pixels = out + colors * 4;

    // palette entry index has k bits per channel, order r,g,b (BGRA in file)
    for (uint32_t i = 0; i < colors; i++) {
        uint32_t r = (i >> (2 * k)) & levels, g = (i >> k) & levels, b = i & levels;
        palette[i * 4] = b * 255 / levels;
        palette[i * 4 + 1] = g * 255 / levels;
        palette[i * 4 + 2] = r * 255 / levels;
    }

    for (int32_t y = 0; y < h; y++) {
        uint8_t *row = pixels + (size_t)(top_down ? y : h - 1 - y) * stride;
        for (int32_t x = 0; x < w; x++) {
            const uint8_t *p = rgb + ((size_t)y * w + x) * 3;
            uint32_t       r = p[0] >> (8 - k);
            uint32_t       g = p[1] >> (8 - k);
            uint32_t       b = p[2] >> (8 - k);
            if (k >= 3) {
                row[x * 3] = b * 255 / levels;
                row[x * 3 + 1] = g * 255 / levels;
                row[x * 3 + 2] = r * 255 / levels;
                continue;
            }
            uint8_t idx = (r << (2 * k)) | (g << k) | b;
            if (k == 2) {
                row[x] = idx;
            } else {
                row[x / 2] |= (x % 2) ? idx : idx << 4;
            }
        }
    }

    int fd = open(out_path, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0644);
    if (fd == -1) {
        perror("Error opening output file");
        free(out);
        return -1;
    }
    int err = write_full(fd, (const uint8_t *)&fh, sizeof(fh)) != 0 ||
              write_full(fd, (const uint8_t *)&ih, sizeof(ih)) != 0 ||
              write_full(fd, out, total) != 0;
    free(out);
    if (close(fd) != 0)
        err = 1;
    return err ? -1 : 0;
}

int reduce_bmp(BMPFile *src, const char *out_path, int k, uint8_t threshold) {
    if (!src || !out_path) {
        fprintf(stderr, "Error: input and output must be set\n");
        return -1;
    }
    if (k < 1 || k > 4) {
        fprintf(stderr, "Error: Bad value for bits: %d. Must be 1..4\n", k);
        return -1;
    }
    size_t size;
    if (rgb_buffer_size(&src->info_header, &size) != 0) {
        return -1;
    }
    uint8_t *buf = malloc(size);
    if (!buf) {
        fprintf(stderr, "Error: Out of memory\n");
        return -1;
    }
    if (read_image(src, buf) != 0) {
        fprintf(stderr, "Error: Could not read pixel data\n");
        free(buf);
        return -1;
    }

    if (k == 1) {
        for (size_t i = 0; i < size; i++) {
            buf[i] = buf[i] >= threshold ? 0xff : 0;
        }
    }

    int err = write_reduced(&src->info_header, buf, out_path, k);
    free(buf);
    return err;
}

int reveal_bmp(BMPFile *stego, const char *out_path) {
    if (!out_path || !stego) {
        fprintf(stderr, "Error: input and output must be set\n");
        return -1;
    }
    const FileHeader fh = stego->file_header;
    if (fh.hidden_sig[0] != 'S' || fh.hidden_sig[1] != 'G') {
        fprintf(stderr, "Error: No hidden image found (missing 'SG' marker)\n");
        return -1;
    }
    int k = fh.k;
    if (k < 1 || k > 4) {
        fprintf(stderr, "Error: Invalid marker, k=%d must be in 1..4\n", k);
        return -1;
    }

    size_t size;
    if (rgb_buffer_size(&stego->info_header, &size) != 0) {
        return -1;
    }
    uint8_t *buf = malloc(size);
    if (!buf) {
        fprintf(stderr, "Error: Out of memory\n");
        return -1;
    }
    if (read_image(stego, buf) != 0) {
        fprintf(stderr, "Error: Could not read pixel data\n");
        free(buf);
        return -1;
    }

    uint8_t mask = (1u << k) - 1;
    for (size_t i = 0; i < size; i++) {
        buf[i] = (buf[i] & mask) << (8 - k);
    }

    int err = write_reduced(&stego->info_header, buf, out_path, k);
    free(buf);
    return err;
}

int bit_reverse_bmp_file(BMPFile *src, const char *out_path) {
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

    uint64_t image_size = src->info_header.image_size;
    uint64_t header_size = sizeof(FileHeader) + sizeof(InfoHeader);

    if (image_size > (UINT32_MAX - header_size) || image_size > SIZE_MAX) {
        fprintf(stderr, "Error: Target bitmap is too large\n");
        return -1;
    }

    uint64_t src_size = (uint64_t)src_w * src_h * 3;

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

    for (int32_t y = 0; y < src_h; y++) {
        for (int32_t x = 0; x < src_w; x++) {
            size_t addr = ((size_t)y * (size_t)src_w + (size_t)x) * 3;
            src_buf[addr] = reverse_bits(src_buf[addr]);
            src_buf[addr + 1] = reverse_bits(src_buf[addr + 1]);
            src_buf[addr + 2] = reverse_bits(src_buf[addr + 2]);
        }
    }

    FileHeader fh = src->file_header;
    InfoHeader ih = src->info_header;

    int fd = open(out_path, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0644);
    if (fd == -1) {
        perror("Error opening output file");
        return -1;
    }

    BMPFile out = {.fd = fd, .file_header = fh, .info_header = ih, .stride = src->stride};

    int err = write_full(fd, (const uint8_t *)&fh, sizeof(fh)) != 0 ||
              write_full(fd, (const uint8_t *)&ih, sizeof(ih)) != 0 ||
              write_image(&out, src_buf) != 0;

    free(src_buf);

    if (close(fd) != 0)
        err = 1;

    return err ? -1 : 0;
}
