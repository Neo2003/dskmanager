#pragma once
#include <QDialog>
#include <QVector>
#include "palette.h"

class QPushButton;
class QLineEdit;
class QLabel;
class FlowLayout;
class QResizeEvent;

namespace Ui { class PaletteDialog; }

// Color picker (single page):
//  - left  : CPC 27 base colours (exact RGB ASIC / PicoGX table)
//  - right : 12-bit CPC Plus color wheel showing all 4096 colours
//  - below : text-only 0-15 R/G/B inputs + RGB (R,G,B) and GRB (0x0GRB) hex inputs
class PaletteDialog : public QDialog {
    Q_OBJECT
public:
    explicit PaletteDialog(const PenColour &initial, QWidget *parent = nullptr);
    ~PaletteDialog() override;

    PenColour result() const;

private:
    void buildCpcGrid();
    void updateCpcButtonsSize();
    void selectCpc(int index);
    void applyPlusCode(int code, QLineEdit *skipEdit = nullptr);
    void updateInputsFromCode(int code, QLineEdit *skipEdit = nullptr);
    void updateCpcHighlight();
    void refreshPreview();
    void resizeEvent(QResizeEvent *event) override;
    void onComponentEdited(QLineEdit *source);
    void onRgbHexEdited();
    void onGrbHexEdited();
    void normalizeComponentEdit(QLineEdit *edit, int value);
    void normalizeHexEdit(QLineEdit *edit, bool rgbOrder);
    QString rgbHex(int code) const; // R,G,B (3 chiffres hexa)
    QString grbHex(int code) const; // G,R,B (format registre CPC Plus 0x0GRB)

    Ui::PaletteDialog *ui = nullptr;
    FlowLayout *m_flow = nullptr;
    QVector<QPushButton *> m_cpcButtons;
    int m_selectedCpc = -1;
    int m_plusCode = 0; // 0x0GRB
    bool m_usePlus = false;
    bool m_guard = false;
};
