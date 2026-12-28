#pragma once
#include <QWidget>
#include <QImage>

// 12-bit CPC Plus colour picker (HSV quantised to 4 bits per channel):
//   2D area: X = clarity (left = light/pastel, right = vivid/saturated)
//            Y = darkness (top = light, bottom = black)
//   vertical slider on the right: hue (rainbow track)
// Each axis is independent: dragging in the 2D area does not change the
// hue, dragging on the slider changes only the hue. During a drag,
// the mouse may leave the widget: its Y coordinate (clamped) keeps driving
// the axis, its X coordinate is ignored.
class ColorPicker12 : public QWidget {
    Q_OBJECT
public:
    explicit ColorPicker12(QWidget *parent = nullptr);

    int selectedCode() const { return m_code; } // 0x0GRB
    void setSelectedCode(int code);             // updates the markers without emitting a signal

    // Static conversions (continuous HSV -> 12-bit 0x0GRB code quantised to 4 bits per channel)
    static int hsvToCode(double h, double s, double v);
    static void codeToHsv(int code, double &h, double &s, double &v);

    QSize sizeHint() const override { return QSize(448, 400); }
    QSize minimumSizeHint() const override { return QSize(200, 180); }

signals:
    void colourSelected(int code);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    enum DragTarget { DragNone, DragArea, DragHue };
    void updateMetrics();
    void rebuildArea();
    void rebuildHueSlider();
    void pickArea(const QPointF &pos);
    void pickHueSlider(const QPointF &pos);
    int currentCode() const;

    int m_areaW = 416;
    int m_areaH = 416;
    int m_gap = 10;
    int m_sliderW = 38;
    int m_sliderX = 426;
    int m_offsetX = 0;
    int m_offsetY = 0;

    QImage m_areaCache;
    QImage m_sliderCache;
    int m_code = 0;   // 0x0GRB
    double m_h = 0.0; // hue 0..1
    double m_v = 1.0; // brightness 0..1 (1 = light, 0 = black)
    double m_c = 0.0; // clarity 0..1 (1 = very light/pastel, 0 = vivid/saturated); s = 1 - c
    DragTarget m_drag = DragNone;
};
