/* Run once by init, as root: put the virtual terminal in graphics mode, so the
 * kernel never draws text over Android's picture, and show the boot picture. */
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define SPLASH_W 1366
#define SPLASH_H 768

/* /splash.raw, centred. The kernel console is not on the panel, so setting the
 * mode here is also what first lights it up. */
static void splash(void)
{
    struct fb_var_screeninfo var;
    struct fb_fix_screeninfo fix;
    static uint32_t row[SPLASH_W];
    uint8_t *mem;
    uint32_t edge, x, y;
    int fb = open("/dev/graphics/fb0", O_RDWR);
    int img = open("/splash.raw", O_RDONLY);

    if (fb < 0 || img < 0 || ioctl(fb, FBIOGET_VSCREENINFO, &var))
        return;
    var.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
    if (ioctl(fb, FBIOPUT_VSCREENINFO, &var) || ioctl(fb, FBIOGET_FSCREENINFO, &fix) ||
            var.bits_per_pixel != 32)
        return;
    mem = mmap(NULL, fix.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fb, 0);
    if (mem == MAP_FAILED)
        return;
    for (y = 0; y < SPLASH_H; y++) {
        if (read(img, row, sizeof(row)) != sizeof(row))
            break;
        if (!y) {
            edge = row[0];
            for (x = 0; x < var.yres * (fix.line_length / 4); x++)
                ((uint32_t *)mem)[x] = edge;
        }
        int dy = (int)y + ((int)var.yres - SPLASH_H) / 2;
        int dx = ((int)var.xres - SPLASH_W) / 2;
        if (dy < 0 || dy >= (int)var.yres)
            continue;
        for (x = 0; x < SPLASH_W; x++)
            if ((int)x + dx >= 0 && (int)x + dx < (int)var.xres)
                ((uint32_t *)(mem + dy * fix.line_length))[x + dx] = row[x];
    }
    ioctl(fb, FBIOBLANK, FB_BLANK_UNBLANK);
    munmap(mem, fix.smem_len);
}

int main(void)
{
    int fd = open("/dev/tty0", O_RDWR);
    int ret = 0;

    if (fd < 0 || ioctl(fd, KDSETMODE, KD_GRAPHICS) < 0) {
        perror("kdgraphics");
        ret = 1;
    }
    if (fd >= 0)
        close(fd);
    splash();
    return ret;
}
