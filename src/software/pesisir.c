// Panel informasi Pesisir. NusaOS, 2026, GPL-3.0.
#include <X11/Xft/Xft.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <png.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <unistd.h>

static Display *layar;
static Window jendela;
static XftDraw *kanvas;
static XftFont *judul, *teks;
static XftColor tinta, laut;
static XImage *maskot;

static void tulis(int x, int y, const char *isi, XftFont *huruf, XftColor *warna) {
  XftDrawStringUtf8(kanvas, warna, huruf, x, y,
                    (const FcChar8 *)isi, strlen(isi));
}

static void muat_maskot(Visual *visual, int kedalaman) {
  png_image gambar = {.version = PNG_IMAGE_VERSION};
  if (!png_image_begin_read_from_file(&gambar, "/opt/nusa/komodo.png"))
    return;
  gambar.format = PNG_FORMAT_RGB;
  unsigned char *data = malloc(PNG_IMAGE_SIZE(gambar));
  if (data && png_image_finish_read(&gambar, NULL, data, 0, NULL)) {
    maskot = XCreateImage(layar, visual, kedalaman, ZPixmap, 0, NULL,
                          276, 222, 32, 0);
    if (maskot) {
      maskot->data = calloc(222, maskot->bytes_per_line);
      if (!maskot->data) exit(1);
      for (int y = 0; y < 222; y++)
        for (int x = 0; x < 276; x++) {
          size_t indeks = ((y * gambar.height / 222) * gambar.width +
                           x * gambar.width / 276) * 3;
          unsigned char *p = data + indeks;
          XPutPixel(maskot, x, y, (p[0] << 16) | (p[1] << 8) | p[2]);
        }
    }
  }
  free(data);
  png_image_free(&gambar);
}

static void gambar_panel(void) {
  struct utsname sistem = {0};
  uname(&sistem);
  GC pena = DefaultGC(layar, 0);
  XSetForeground(layar, pena, 0xdce5e8);
  XFillRectangle(layar, jendela, pena, 0, 0, 276, 286);
  if (maskot) XPutImage(layar, jendela, pena, maskot, 0, 0, 0, 28, 276, 222);
  tulis(308, 50, "NusaOS", judul, &tinta);
  tulis(310, 80, "Komodo   /   0.1.0", teks, &laut);
  tulis(310, 122, "Arsitektur", teks, &tinta);
  tulis(450, 122, sistem.machine, teks, &laut);
  tulis(310, 151, "Desktop", teks, &tinta);
  tulis(450, 151, "Pesisir", teks, &laut);
  tulis(310, 180, "Lisensi kernel", teks, &tinta);
  tulis(450, 180, "GPLv3", teks, &laut);
  XSetForeground(layar, pena, 0xc9efe9);
  XFillRectangle(layar, jendela, pena, 308, 211, 227, 43);
  tulis(326, 238, "Buka Fastfetch    Enter", teks, &laut);
}

int main(void) {
  layar = XOpenDisplay(NULL);
  if (!layar) return 1;
  Visual *visual = DefaultVisual(layar, 0);
  Colormap peta = DefaultColormap(layar, 0);
  jendela = XCreateSimpleWindow(layar, DefaultRootWindow(layar), 0, 0,
                                574, 286, 0, 0, 0xf7fafb);
  XStoreName(layar, jendela, "Tentang NusaOS");
  XSizeHints batas = {.flags=PMinSize|PMaxSize, .min_width=574, .max_width=574,
                      .min_height=286, .max_height=286};
  XSetWMNormalHints(layar, jendela, &batas);
  Atom tutup = XInternAtom(layar, "WM_DELETE_WINDOW", False);
  XSetWMProtocols(layar, jendela, &tutup, 1);
  XSelectInput(layar, jendela, ExposureMask|KeyPressMask|ButtonPressMask);
  kanvas = XftDrawCreate(layar, jendela, visual, peta);
  judul = XftFontOpenName(layar, 0, "DejaVu Sans:bold:pixelsize=32");
  teks = XftFontOpenName(layar, 0, "DejaVu Sans:pixelsize=15");
  if (!kanvas || !judul || !teks ||
      !XftColorAllocName(layar, visual, peta, "#162d39", &tinta) ||
      !XftColorAllocName(layar, visual, peta, "#07685f", &laut)) return 1;
  muat_maskot(visual, DefaultDepth(layar, 0));
  XMapWindow(layar, jendela);
  for (;;) {
    XEvent aksi;
    XNextEvent(layar, &aksi);
    if (aksi.type == Expose && !aksi.xexpose.count) gambar_panel();
    KeySym kunci = aksi.type == KeyPress ? XLookupKeysym(&aksi.xkey, 0) : 0;
    if (kunci == XK_Escape || (aksi.type == ClientMessage &&
        aksi.xclient.data.l[0] == tutup)) break;
    if (kunci == XK_Return || (aksi.type == ButtonPress &&
        aksi.xbutton.x >= 308 && aksi.xbutton.x < 535 &&
        aksi.xbutton.y >= 211 && aksi.xbutton.y < 254)) {
      XCloseDisplay(layar);
      execlp("st", "st", "-t", "NusaOS", "-g", "86x18", "-e", "bash",
             "-c", "fastfetch; exec bash", (char *)NULL);
      return 1;
    }
  }
  XCloseDisplay(layar);
  return 0;
}
