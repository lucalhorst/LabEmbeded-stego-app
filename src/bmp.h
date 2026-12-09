#ifndef BMP_H
#define BMP_H

#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>

#pragma pack(push, 1)
typedef struct file_header {
    uint16_t sig;
    uint32_t file_size;
    uint8_t  hidden_sig[2];
    uint8_t  k;
    uint8_t  _pad;
    uint32_t offset;
} FileHeader;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct info_header {
    uint32_t header_size;
    int32_t  width;
    int32_t  height;
    uint16_t planes;
    uint16_t color_depth;
    uint32_t compression;
    uint32_t image_size;
    int32_t  x_ppm;
    int32_t  y_ppm;
    uint32_t colors_used;
    uint32_t colors_important;
} InfoHeader;
#pragma pack(pop)

typedef struct bmp_file {
    int        fd;
    FileHeader file_header;
    InfoHeader info_header;
    uint32_t   stride;
} BMPFile;

uint32_t bmp_stride(int32_t width, uint16_t color_depth);
int      open_bmp_file(const char *path, bool read_only, BMPFile **file);
int      close_bmp_file(BMPFile *file);
int      print_ansi_image(BMPFile *file);

// reads the raw pixel data from the file
// int read_image_raw(BMPFile *file, uint8_t *buf, uint32_t size);
// int write_image_raw(BMPFile *file, uint8_t *buf, uint32_t size);

// buf must be width*abs(height)*3 bytes: padding-free, top row first, RGB order
//  r=buf[(y*width + x)*3]; g=buf[(y*width + x)*3+1]; b=buf[(y*width + x)*3+2];
int read_image_raw(BMPFile *file, uint8_t *buf, uint32_t size);
// int write_image_raw(BMPFile *file, uint8_t *buf, uint32_t size);

// buf must be size file->info_header.width*file->info_header.height*3
// pixel layout
//  r=buf[(x*3)   + (y*file->info_header.width)];
//  g=buf[(x*3+1) + (y*file->info_header.width)];
//  b=buf[(x*3+2) + (y*file->info_header.width)];
int read_image(BMPFile *file, uint8_t *buf);
int write_image(BMPFile *file, uint8_t *buf);

// nearest-neighbour scaling of padding-free RGB buffers
void resize_nearest(const uint8_t *src,
                    int32_t        src_w,
                    int32_t        src_h,
                    uint8_t       *dst,
                    int32_t        dst_w,
                    int32_t        dst_h);

// resizes src into a new file at out_path; returns 0 on success
int resize_bmp_file(BMPFile *src, const char *out_path, int32_t width, int32_t height);
int bit_reverse_bmp_file(BMPFile *src, const char *out_path);

// hides secret in cover using k bits per channel (k=1..4); returns 0 on success
int hide_bmp(BMPFile *cover, BMPFile *secret, const char *out_path, int k, uint8_t threshold);

// reduces to k bits per channel (k=1: 4-bit, k=2: 8-bit, k=3,4: 24-bit BMP); returns 0 on success
int reduce_bmp(BMPFile *src, const char *out_path, int k, uint8_t threshold);

// extracts the hidden image of a stego bmp into a k-bit reduced bmp at out_path
// (k=1: 4-bit, k=2: 8-bit, k=3,4: 24-bit); returns 0 on success
int reveal_bmp(BMPFile *stego, const char *out_path);

#endif /* BMP_H */
