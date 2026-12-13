#include "display.hpp"
#include <QPainter>
#include <algorithm>
#include <cmath>
#include "engine_config.hpp"

namespace lcd {
QImage &frame() {
    static QImage image(ENGINE_LCD_WIDTH, ENGINE_LCD_HEIGHT, QImage::Format_RGB32);
    return image;
}
// The engine supplies polygons in display order. Rasterize the same coverage
// into an ID image so even partially occluded instances can be picked.
static QImage meshIds(ENGINE_LCD_WIDTH, ENGINE_LCD_HEIGHT, QImage::Format_RGB32);
static int currentMesh = -1;
static int selectedMesh = -1;
void beginScene(int selected) {
    selectedMesh = selected;
    currentMesh = -1;
    meshIds.fill(Qt::black);
}
void beginMesh(int index) { currentMesh = index; }
int meshAt(QPoint pixel) { return int(meshIds.pixel(pixel) & 0x00ffffff) - 1; }
static QColor rgb(quint16 v) {
    return QColor((v >> 11) * 255 / 31, ((v >> 5) & 63) * 255 / 63, (v & 31) * 255 / 31);
}
static void ink(QPainter &p, bool fill, quint16 c) {
    p.setPen(rgb(c));
    if (fill)
        p.setBrush(rgb(c));
}
void clear(quint16 c) { frame().fill(rgb(c)); }
void circle(bool fill, int x, int y, int r, quint16 c) {
    QPainter p(&frame());
    ink(p, fill, c);
    p.drawEllipse(QPoint(x, y), r, r);
}
void rect(bool fill, int x, int y, int w, int h, quint16 c) {
    QPainter p(&frame());
    ink(p, fill, c);
    p.drawRect(x, y, w - 1, h - 1);
}
void texturedTriangle(float x0, float y0, float u0, float v0, float x1, float y1, float u1, float v1,
                      float x2, float y2, float u2, float v2, const quint16 *texture,
                      quint16 width, quint16 height, quint16 tint) {
    auto &image = frame();
    const double area = (x1 - x0) * double(y2 - y0) - (x2 - x0) * double(y1 - y0);
    if (std::abs(area) < 1e-8)
        return;
    const int left = std::clamp(std::floor(std::min({x0, x1, x2})), 0.f, float(image.width()));
    const int right = std::clamp(std::ceil(std::max({x0, x1, x2})), 0.f, float(image.width()));
    const int top = std::clamp(std::floor(std::min({y0, y1, y2})), 0.f, float(image.height()));
    const int bottom = std::clamp(std::ceil(std::max({y0, y1, y2})), 0.f, float(image.height()));
    for (int y = top; y < bottom; ++y) {
        auto *pixels = reinterpret_cast<QRgb *>(image.scanLine(y));
        auto *ids = reinterpret_cast<QRgb *>(meshIds.scanLine(y));
        for (int x = left; x < right; ++x) {
            const double dx = x + 0.5 - x0, dy = y + 0.5 - y0;
            const double b = (dx * (y2 - y0) - dy * (x2 - x0)) / area;
            const double c = (dy * (x1 - x0) - dx * (y1 - y0)) / area;
            if (b < 0 || c < 0 || b + c > 1)
                continue;
            const double u = std::clamp(u0 + b * (u1 - u0) + c * (u2 - u0), 0., 1.);
            const double v = std::clamp(v0 + b * (v1 - v0) + c * (v2 - v0), 0., 1.);
            const auto texel = texture[std::min(int(v * height), height - 1) * width +
                                       std::min(int(u * width), width - 1)];
            int r = (texel >> 11) * (tint >> 11) * 255 / (31 * 31);
            int g = ((texel >> 5) & 63) * ((tint >> 5) & 63) * 255 / (63 * 63);
            int blue = (texel & 31) * (tint & 31) * 255 / (31 * 31);
            if (currentMesh >= 0 && currentMesh == selectedMesh) {
                r = (3 * r + 255) / 4;
                g = (3 * g + 214) / 4;
                blue = (3 * blue + 90) / 4;
            }
            pixels[x] = qRgb(r, g, blue);
            ids[x] = 0xff000000u | unsigned(currentMesh + 1);
        }
    }
}
void masked(int x, int y, int width, int height, int srcWidth, int srcHeight,
            const quint8 *pixels, const quint8 *mask) {
    auto &image = frame();
    const QRect target = QRect(x, y, width, height).intersected(image.rect());
    for (int row = target.top(); row <= target.bottom(); ++row) {
        auto *colors = reinterpret_cast<QRgb *>(image.scanLine(row));
        auto *ids = reinterpret_cast<QRgb *>(meshIds.scanLine(row));
        const int sourceRow = (row - y) * srcHeight / height;
        for (int col = target.left(); col <= target.right(); ++col) {
            const int i = sourceRow * srcWidth + (col - x) * srcWidth / width;
            if (!(mask[i / 8] & (128 >> (i % 8))))
                continue;
            const quint8 c = pixels[i];
            int r = (c >> 5) * 255 / 7, g = ((c >> 2) & 7) * 255 / 7, b = (c & 3) * 85;
            if (currentMesh >= 0 && currentMesh == selectedMesh) {
                r = (3 * r + 255) / 4;
                g = (3 * g + 214) / 4;
                b = (3 * b + 90) / 4;
            }
            colors[col] = qRgb(r, g, b);
            ids[col] = 0xff000000u | unsigned(currentMesh + 1);
        }
    }
}
void polygonAlpha(quint16 *x, quint16 *y, int n, quint16 color, quint8 alpha) {
    QPolygon shape;
    for (int i = 0; i < n; ++i)
        shape << QPoint(x[i], y[i]);
    QPainter painter(&frame());
    QColor ink = rgb(color);
    ink.setAlpha(alpha);
    painter.setBrush(ink);
    painter.setPen(Qt::NoPen);
    painter.drawPolygon(shape);
}
void polygon(bool fill, quint16 *x, quint16 *y, int n, quint16 c) {
    QPolygon shape;
    for (int i = 0; i < n; ++i)
        shape << QPoint(x[i], y[i]);
    QPainter p(&frame());
    QColor color = rgb(c);
    if (currentMesh >= 0 && currentMesh == selectedMesh)
        color = QColor((color.red() * 3 + 255) / 4, (color.green() * 3 + 214) / 4,
                       (color.blue() * 3 + 90) / 4);
    p.setPen(color);
    if (fill)
        p.setBrush(color);
    p.drawPolygon(shape);
    QPainter ids(&meshIds);
    const auto id = QColor::fromRgb(0xff000000u | unsigned(currentMesh + 1));
    ids.setPen(id);
    if (fill)
        ids.setBrush(id);
    ids.drawPolygon(shape);
}
void triangle(bool fill, int x, int y, int u, int v, int a, int b, quint16 c) {
    const QPoint points[] = {{x, y}, {u, v}, {a, b}};
    QPainter p(&frame());
    ink(p, fill, c);
    p.drawPolygon(points, 3);
}
void line(int x, int y, int u, int v, quint16 c) {
    QPainter p(&frame());
    p.setPen(rgb(c));
    p.drawLine(x, y, u, v);
}
void pixel(int x, int y, quint16 c) {
    if (frame().rect().contains(x, y))
        frame().setPixelColor(x, y, rgb(c));
}
void text(int x, int y, const char *s, quint16 c, int size) {
    QPainter p(&frame());
    p.setPen(rgb(c));
    QFont font = p.font();
    font.setPixelSize(size);
    p.setFont(font);
    p.drawText(x, y + size, QString::fromUtf8(s));
}
void blit(int x, int y, int w, int h, const quint8 *data) {
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const int c = data[j * w + i];
            pixel(x + i, y + j,
                  ((c >> 5) * 31 / 7 << 11) | (((c >> 2) & 7) * 63 / 7 << 5) | ((c & 3) * 31 / 3));
        }
}
void blit(int x, int y, int w, int h, const quint16 *data) {
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i)
            pixel(x + i, y + j, data[j * w + i]);
}
} // namespace lcd
