#include "colorpicker12.h"
#include "palette.h"

#include <QPainter>
#include <QMouseEvent>
#include <cmath>
#include <algorithm>

static inline double clamp01(double v)
{
    return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

static inline int toNibble(double v)
{
    v = clamp01(v);
    int n = int(std::floor(v * 15.0 + 0.5));
    if (n < 0) n = 0;
    if (n > 15) n = 15;
    return n;
}

ColorPicker12::ColorPicker12(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(200, 180);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setCursor(Qt::CrossCursor);
    setFocusPolicy(Qt::NoFocus);
    updateMetrics();
    rebuildHueSlider();
    rebuildArea();
}

void ColorPicker12::updateMetrics()
{
    // Zone 2D toujours carrée, centrée dans le widget avec le slider de teinte à droite.
    m_gap = 10;
    m_sliderW = 38;
    const int availW = qMax(40, width() - m_sliderW - m_gap);
    const int side = qMax(40, qMin(availW, height()));
    m_areaW = side;
    m_areaH = side;
    const int blockW = side + m_gap + m_sliderW;
    m_offsetX = qMax(0, (width() - blockW) / 2);
    m_offsetY = qMax(0, (height() - side) / 2);
    m_sliderX = m_offsetX + side + m_gap;
}

void ColorPicker12::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateMetrics();
    rebuildHueSlider();
    rebuildArea();
}

int ColorPicker12::hsvToCode(double h, double s, double v)
{
    h = h - std::floor(h);
    s = clamp01(s);
    v = clamp01(v);
    const double hh = h * 6.0;
    int i = int(std::floor(hh));
    const double f = hh - i;
    const double p = v * (1.0 - s);
    const double q = v * (1.0 - s * f);
    const double t = v * (1.0 - s * (1.0 - f));
    double r, g, b;
    switch (i % 6) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
    return CpcColours::makePlus12(toNibble(r), toNibble(g), toNibble(b));
}

void ColorPicker12::codeToHsv(int code, double &h, double &s, double &v)
{
    const double r = CpcColours::plusR(code) / 15.0;
    const double g = CpcColours::plusG(code) / 15.0;
    const double b = CpcColours::plusB(code) / 15.0;
    const double mx = std::max(r, std::max(g, b));
    const double mn = std::min(r, std::min(g, b));
    const double d = mx - mn;
    v = mx;
    if (d < 1e-9) {
        h = 0.0;
        s = 0.0;
        return;
    }
    s = (mx > 0.0) ? d / mx : 0.0;
    if (mx == r)
        h = (g - b) / d;
    else if (mx == g)
        h = 2.0 + (b - r) / d;
    else
        h = 4.0 + (r - g) / d;
    h /= 6.0;
    if (h < 0.0) h += 1.0;
}

int ColorPicker12::currentCode() const
{
    return hsvToCode(m_h, 1.0 - m_c, m_v);
}

void ColorPicker12::setSelectedCode(int code)
{
    code &= 0xFFF;
    double h, s, v;
    codeToHsv(code, h, s, v);
    m_code = code;
    m_h = h;
    m_v = v;
    m_c = 1.0 - s;
    rebuildArea();
    update();
}

void ColorPicker12::rebuildArea()
{
    // Zone 2D pour la teinte courante :
    //   X (gauche -> droite) : clarté (1 -> 0), donc saturation (0 -> 1)
    //   Y (haut -> bas)      : luminosité (1 -> 0, noir en bas)
    m_areaCache = QImage(m_areaW, m_areaH, QImage::Format_RGB32);
    for (int y = 0; y < m_areaH; y++) {
        const double v = 1.0 - double(y) / double(m_areaH - 1);
        QRgb *line = reinterpret_cast<QRgb *>(m_areaCache.scanLine(y));
        for (int x = 0; x < m_areaW; x++) {
            const double c = 1.0 - double(x) / double(m_areaW - 1);
            const double s = 1.0 - c;
            const int code = hsvToCode(m_h, s, v);
            line[x] = qRgb(CpcColours::plusR(code) * 17,
                           CpcColours::plusG(code) * 17,
                           CpcColours::plusB(code) * 17);
        }
    }
}

void ColorPicker12::rebuildHueSlider()
{
    // Piste arc-en-ciel (teinte pure, quantifiée 12 bits) : haut = rouge (0°), bas = 360°.
    m_sliderCache = QImage(m_sliderW, m_areaH, QImage::Format_RGB32);
    for (int y = 0; y < m_areaH; y++) {
        const double h = double(y) / double(m_areaH - 1);
        const int code = hsvToCode(h, 1.0, 1.0);
        const QRgb col = qRgb(CpcColours::plusR(code) * 17,
                              CpcColours::plusG(code) * 17,
                              CpcColours::plusB(code) * 17);
        QRgb *line = reinterpret_cast<QRgb *>(m_sliderCache.scanLine(y));
        for (int x = 0; x < m_sliderW; x++) line[x] = col;
    }
}

void ColorPicker12::pickArea(const QPointF &pos)
{
    // Pendant un glisser, x et y sont bornés à la zone : aucune influence sur la teinte.
    const double x = clamp01((pos.x() - m_offsetX) / double(m_areaW - 1));
    const double y = clamp01((pos.y() - m_offsetY) / double(m_areaH - 1));
    m_c = 1.0 - x;  // gauche = clair, droite = vif
    m_v = 1.0 - y;  // haut = clair, bas = noir
    const int code = currentCode();
    const bool changed = (code != m_code);
    m_code = code;
    update();
    if (changed) emit colourSelected(code);
}

void ColorPicker12::pickHueSlider(const QPointF &pos)
{
    // Seul Y compte (X est ignoré, même si la souris sort du slider).
    const double y = clamp01((pos.y() - m_offsetY) / double(m_areaH - 1));
    m_h = y;
    const int code = currentCode();
    const bool changed = (code != m_code);
    m_code = code;
    rebuildArea(); // la zone 2D dépend de la teinte
    update();
    if (changed) emit colourSelected(code);
}

void ColorPicker12::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    if (!m_areaCache.isNull()) p.drawImage(m_offsetX, m_offsetY, m_areaCache);
    if (!m_sliderCache.isNull()) p.drawImage(m_sliderX, m_offsetY, m_sliderCache);

    p.setPen(QPen(QColor(50, 50, 50), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(m_offsetX, m_offsetY, m_areaW - 1, m_areaH - 1);
    p.drawRect(m_sliderX, m_offsetY, m_sliderW - 1, m_areaH - 1);

    // marqueur zone 2D (clarté x obscurité)
    const QPointF mp(m_offsetX + (1.0 - m_c) * (m_areaW - 1),
                     m_offsetY + (1.0 - m_v) * (m_areaH - 1));
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(Qt::black, 4));
    p.drawEllipse(mp, 6, 6);
    p.setPen(QPen(Qt::white, 2));
    p.drawEllipse(mp, 6, 6);
    p.setPen(QPen(Qt::white, 1));
    p.drawLine(QPointF(mp.x() - 9, mp.y()), QPointF(mp.x() + 9, mp.y()));
    p.drawLine(QPointF(mp.x(), mp.y() - 9), QPointF(mp.x(), mp.y() + 9));

    // marqueur du slider de teinte
    const double sy = m_offsetY + m_h * (m_areaH - 1);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(QPen(Qt::black, 5));
    p.drawLine(QPointF(m_sliderX - 4, sy), QPointF(m_sliderX + m_sliderW + 4, sy));
    p.setPen(QPen(Qt::white, 2));
    p.drawLine(QPointF(m_sliderX - 4, sy), QPointF(m_sliderX + m_sliderW + 4, sy));
}

void ColorPicker12::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) return;
    const QPointF pos = event->position();
    if (pos.x() >= m_offsetX && pos.x() <= m_offsetX + m_areaW &&
        pos.y() >= m_offsetY && pos.y() <= m_offsetY + m_areaH) {
        m_drag = DragArea;
        pickArea(pos);
    } else if (pos.x() >= m_sliderX - 2 && pos.x() <= m_sliderX + m_sliderW + 2 &&
               pos.y() >= m_offsetY && pos.y() <= m_offsetY + m_areaH) {
        m_drag = DragHue;
        pickHueSlider(pos);
    } else {
        m_drag = DragNone;
    }
}

void ColorPicker12::mouseMoveEvent(QMouseEvent *event)
{
    if (!(event->buttons() & Qt::LeftButton)) return;
    const QPointF pos = event->position();
    // Le glisser continue même si la souris sort du contrôle : on borne
    // uniquement la/les coordonnée(s) utile(s).
    if (m_drag == DragHue) {
        pickHueSlider(pos); // seul Y compte, X ignoré
    } else if (m_drag == DragArea) {
        pickArea(pos);      // X et Y bornés à la zone 2D
    }
}

void ColorPicker12::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) m_drag = DragNone;
}
