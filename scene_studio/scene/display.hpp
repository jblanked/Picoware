#pragma once
#include <QImage>
namespace lcd {
QImage &frame();
void beginScene(int selected);
void beginMesh(int index);
int meshAt(QPoint pixel);
void clear(quint16 color);
void circle(bool fill, int x, int y, int r, quint16 color);
void rect(bool fill, int x, int y, int w, int h, quint16 color);
void texturedTriangle(float x0, float y0, float u0, float v0, float x1, float y1, float u1, float v1,
                      float x2, float y2, float u2, float v2, const quint16 *texture,
                      quint16 width, quint16 height, quint16 tint);
void masked(int x, int y, int width, int height, int srcWidth, int srcHeight,
            const quint8 *pixels, const quint8 *mask);
void polygonAlpha(quint16 *x, quint16 *y, int n, quint16 color, quint8 alpha);
void polygon(bool fill, quint16 *x, quint16 *y, int n, quint16 color);
void triangle(bool fill, int x, int y, int u, int v, int a, int b, quint16 color);
void line(int x, int y, int u, int v, quint16 color);
void pixel(int x, int y, quint16 color);
void text(int x, int y, const char *s, quint16 color, int size);
void blit(int x, int y, int w, int h, const quint8 *data);
void blit(int x, int y, int w, int h, const quint16 *data);
} // namespace lcd
