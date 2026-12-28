#pragma once
#include <QWidget>
#include <QImage>

// Sélecteur de couleurs CPC Plus 12 bits (HSV quantifié 4 bits/canal) :
//   zone 2D : X = clarté (gauche = clair/pastel, droite = vif/saturé)
//             Y = obscurité (haut = clair, bas = noir)
//   slider vertical à droite : teinte (hue, piste arc-en-ciel)
// Chaque axe est indépendant : glisser dans la zone 2D ne change pas la
// teinte, glisser sur le slider ne change que la teinte. Pendant un glisser,
// la souris peut sortir du contrôle : sa coordonnée Y (bornée) continue de
// piloter l'axe, sa coordonnée X est ignorée.
class ColorPicker12 : public QWidget {
    Q_OBJECT
public:
    explicit ColorPicker12(QWidget *parent = nullptr);

    int selectedCode() const { return m_code; } // 0x0GRB
    void setSelectedCode(int code);             // met à jour les marqueurs sans émettre

    // Conversions statiques (HSV continu -> code 12 bits 0x0GRB quantifié 4 bits/canal)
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
    double m_h = 0.0; // teinte 0..1
    double m_v = 1.0; // luminosité 0..1 (1 = clair, 0 = noir)
    double m_c = 0.0; // clarté 0..1 (1 = très clair/pastel, 0 = vif/saturé) ; s = 1 - c
    DragTarget m_drag = DragNone;
};
