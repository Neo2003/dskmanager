#include "palettedialog.h"
#include "ui_palettedialog.h"
#include "colorpicker12.h"
#include "flowlayout.h"

#include <QDialogButtonBox>
#include <QGridLayout>
#include <QResizeEvent>
#include <QFont>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <climits>

static int hexDigit(QChar c)
{
    if (c >= '0' && c <= '9') return c.unicode() - '0';
    if (c >= 'A' && c <= 'F') return c.unicode() - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c.unicode() - 'a' + 10;
    return -1;
}

PaletteDialog::PaletteDialog(const PenColour &initial, QWidget *parent)
    : QDialog(parent)
{
    ui = new Ui::PaletteDialog;
    ui->setupUi(this);
    ui->buttonBox->button(QDialogButtonBox::Ok)->setText("Valider");
    ui->buttonBox->button(QDialogButtonBox::Cancel)->setText("Annuler");

    // Validators: text only, 0-15 for components, 0-F x3 for hex fields.
    QRegularExpression compRe("^(0|[1-9]|1[0-5])?$");
    auto *compVal = new QRegularExpressionValidator(compRe, this);
    for (auto *e : {ui->redEdit, ui->greenEdit, ui->blueEdit}) {
        e->setValidator(compVal);
        e->setAlignment(Qt::AlignCenter);
    }
    QRegularExpression hexRe("^[0-9A-Fa-f]{0,3}$");
    auto *hexVal = new QRegularExpressionValidator(hexRe, this);
    for (auto *e : {ui->rgbEdit, ui->grbEdit}) {
        e->setValidator(hexVal);
        e->setAlignment(Qt::AlignCenter);
    }

    buildCpcGrid();
    ui->mainLayout->setStretch(3, 1); // la ligne du picker prend la place verticale restante
    ui->pickerRow->setStretch(0, 1);
    ui->pickerRow->setStretch(1, 0);
    ui->pickerRow->setStretch(2, 1);
    ui->previewLayout->setStretch(0, 0);
    ui->previewLayout->setStretch(1, 1);
    updateCpcButtonsSize();

    if (initial.isPlus) {
        m_usePlus = true;
        m_plusCode = initial.plus12 & 0xFFF;
        m_selectedCpc = -1;
        ui->colorPicker->setSelectedCode(m_plusCode);
    } else {
        m_usePlus = false;
        m_selectedCpc = (initial.cpc >= 0 && initial.cpc < 27) ? initial.cpc : 0;
        m_plusCode = CpcColours::cpcToPlus12(m_selectedCpc);
        ui->colorPicker->setSelectedCode(m_plusCode);
    }
    updateInputsFromCode(m_plusCode, nullptr);

    connect(ui->colorPicker, &ColorPicker12::colourSelected, this, [this](int code) {
        applyPlusCode(code, nullptr);
    });
    connect(ui->redEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        if (!m_guard) onComponentEdited(ui->redEdit);
    });
    connect(ui->greenEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        if (!m_guard) onComponentEdited(ui->greenEdit);
    });
    connect(ui->blueEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        if (!m_guard) onComponentEdited(ui->blueEdit);
    });
    connect(ui->redEdit, &QLineEdit::editingFinished, this, [this]() {
        normalizeComponentEdit(ui->redEdit, CpcColours::plusR(m_plusCode));
    });
    connect(ui->greenEdit, &QLineEdit::editingFinished, this, [this]() {
        normalizeComponentEdit(ui->greenEdit, CpcColours::plusG(m_plusCode));
    });
    connect(ui->blueEdit, &QLineEdit::editingFinished, this, [this]() {
        normalizeComponentEdit(ui->blueEdit, CpcColours::plusB(m_plusCode));
    });
    connect(ui->rgbEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        if (!m_guard) onRgbHexEdited();
    });
    connect(ui->grbEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        if (!m_guard) onGrbHexEdited();
    });
    connect(ui->rgbEdit, &QLineEdit::editingFinished, this, [this]() {
        normalizeHexEdit(ui->rgbEdit, true);
    });
    connect(ui->grbEdit, &QLineEdit::editingFinished, this, [this]() {
        normalizeHexEdit(ui->grbEdit, false);
    });

    connect(ui->buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    updateCpcHighlight();
    refreshPreview();
}

PaletteDialog::~PaletteDialog()
{
    delete ui;
}

void PaletteDialog::buildCpcGrid()
{
    m_flow = new FlowLayout(ui->cpcContainer, 6, 6);
    m_flow->setContentsMargins(0, 0, 0, 0);
    for (int i = 0; i < 27; i++) {
        const CpcColours::Info &inf = CpcColours::info(i);
        auto *btn = new QPushButton(ui->cpcContainer);
        btn->setFixedSize(36, 36);
        btn->setText(QString::number(i));
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setToolTip(QString("BASIC %1 - %2\nINKR %3\nCanonique %4\nRGB ASIC %5")
                        .arg(i).arg(inf.name).arg(inf.inkr).arg(inf.canonicalHex).arg(inf.asicHex));
        connect(btn, &QPushButton::clicked, this, [this, i]() { selectCpc(i); });
        m_flow->addWidget(btn);
        m_cpcButtons.append(btn);
    }
}

void PaletteDialog::updateCpcButtonsSize()
{
    if (!m_flow || m_cpcButtons.isEmpty() || !ui) return;
    const QMargins m = ui->mainLayout->contentsMargins();
    const int availW = qMax(80, width() - m.left() - m.right() - 2);
    const int budget = qBound(34, int(height() * 0.24), 150); // hauteur max reservee aux 27 couleurs
    const int sp = 6;
    int bestS = 14;
    int chosenS = 0;
    // Prefere le moins de lignes possible avec des carres confortables (>= 30 px),
    // sinon prend la plus grande taille qui tient dans la largeur et le budget vertical.
    for (int rows = 1; rows <= 27; rows++) {
        const int cols = (27 + rows - 1) / rows;
        const int maxByW = (availW - (cols - 1) * sp) / cols;
        const int maxByH = (budget - (rows - 1) * sp) / rows;
        const int s = qMin(40, qMin(maxByW, maxByH));
        if (s > bestS) bestS = s;
        if (chosenS == 0 && s >= 30) chosenS = s;
    }
    if (chosenS > 0) bestS = chosenS;
    bestS = qBound(14, bestS, 40);
    const int colsActual = qMax(1, (availW + sp) / (bestS + sp));
    const int rowsActual = (27 + colsActual - 1) / colsActual;
    const int h = rowsActual * bestS + (rowsActual - 1) * sp;
    ui->cpcContainer->setFixedHeight(h);
    const int fontPx = qBound(7, int(bestS * 0.42), 14);
    for (QPushButton *btn : m_cpcButtons) {
        btn->setFixedSize(bestS, bestS);
        QFont f = btn->font();
        f.setPixelSize(fontPx);
        f.setBold(true);
        btn->setFont(f);
    }
    m_flow->invalidate();
    ui->cpcContainer->updateGeometry();
}

void PaletteDialog::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    updateCpcButtonsSize();
}

void PaletteDialog::updateCpcHighlight()
{
    for (int i = 0; i < m_cpcButtons.size(); i++) {
        QPushButton *btn = m_cpcButtons[i];
        QColor c = CpcColours::color(i);
        int lum = (299 * c.red() + 587 * c.green() + 114 * c.blue()) / 1000;
        QString fg = lum > 130 ? "#000000" : "#FFFFFF";
        QString border = (i == m_selectedCpc) ? "3px solid #1E6FFF" : "1px solid #404040";
        btn->setStyleSheet(QString("QPushButton { background-color: rgb(%1,%2,%3); color: %4; "
                                   "border: %5; border-radius: 2px; font-weight: bold; }")
                           .arg(c.red()).arg(c.green()).arg(c.blue()).arg(fg).arg(border));
    }
}

QString PaletteDialog::rgbHex(int code) const
{
    // RGB = R, G, B
    auto d = [](int v) { return QString("%1").arg(v & 0xF, 1, 16).toUpper(); };
    return d(CpcColours::plusR(code)) + d(CpcColours::plusG(code)) + d(CpcColours::plusB(code));
}

QString PaletteDialog::grbHex(int code) const
{
    // CPC Plus register format 0x0GRB = G, R, B
    auto d = [](int v) { return QString("%1").arg(v & 0xF, 1, 16).toUpper(); };
    return d(CpcColours::plusG(code)) + d(CpcColours::plusR(code)) + d(CpcColours::plusB(code));
}

void PaletteDialog::updateInputsFromCode(int code, QLineEdit *skipEdit)
{
    m_guard = true;
    const QString r = QString::number(CpcColours::plusR(code));
    const QString g = QString::number(CpcColours::plusG(code));
    const QString b = QString::number(CpcColours::plusB(code));
    if (ui->redEdit != skipEdit) ui->redEdit->setText(r);
    if (ui->greenEdit != skipEdit) ui->greenEdit->setText(g);
    if (ui->blueEdit != skipEdit) ui->blueEdit->setText(b);
    if (ui->rgbEdit != skipEdit) ui->rgbEdit->setText(rgbHex(code));
    if (ui->grbEdit != skipEdit) ui->grbEdit->setText(grbHex(code));
    m_guard = false;
}

void PaletteDialog::selectCpc(int index)
{
    if (index < 0 || index >= 27) return;
    m_selectedCpc = index;
    m_usePlus = false;
    m_plusCode = CpcColours::cpcToPlus12(index);
    updateInputsFromCode(m_plusCode, nullptr);
    ui->colorPicker->setSelectedCode(m_plusCode);
    updateCpcHighlight();
    refreshPreview();
}

void PaletteDialog::applyPlusCode(int code, QLineEdit *skipEdit)
{
    code &= 0xFFF;
    m_usePlus = true;
    m_plusCode = code;
    m_selectedCpc = -1;
    updateInputsFromCode(code, skipEdit);
    // Ne pas réinjecter la couleur dans le picker s'il vient de l'émettre :
    // cela réinitialiserait sa teinte interne (perdue pour les gris/noirs).
    if (ui->colorPicker->selectedCode() != code)
        ui->colorPicker->setSelectedCode(code);
    updateCpcHighlight();
    refreshPreview();
}

void PaletteDialog::onComponentEdited(QLineEdit *source)
{
    bool okR = false, okG = false, okB = false;
    const QString tr = ui->redEdit->text();
    const QString tg = ui->greenEdit->text();
    const QString tb = ui->blueEdit->text();
    if (tr.isEmpty() || tg.isEmpty() || tb.isEmpty()) return;
    int r = tr.toInt(&okR);
    int g = tg.toInt(&okG);
    int b = tb.toInt(&okB);
    if (!okR || !okG || !okB) return;
    if (r < 0 || r > 15 || g < 0 || g > 15 || b < 0 || b > 15) return;
    applyPlusCode(CpcColours::makePlus12(r, g, b), source);
}

void PaletteDialog::onRgbHexEdited()
{
    const QString t = ui->rgbEdit->text();
    if (t.size() != 3) return;
    int r = hexDigit(t[0]), g = hexDigit(t[1]), b = hexDigit(t[2]);
    if (r < 0 || g < 0 || b < 0) return;
    applyPlusCode(CpcColours::makePlus12(r, g, b), ui->rgbEdit);
}

void PaletteDialog::onGrbHexEdited()
{
    const QString t = ui->grbEdit->text();
    if (t.size() != 3) return;
    int g = hexDigit(t[0]), r = hexDigit(t[1]), b = hexDigit(t[2]);
    if (r < 0 || g < 0 || b < 0) return;
    applyPlusCode(CpcColours::makePlus12(r, g, b), ui->grbEdit);
}

void PaletteDialog::normalizeComponentEdit(QLineEdit *edit, int value)
{
    const QString cur = edit->text();
    bool ok = false;
    int v = cur.toInt(&ok);
    if (!ok || v < 0 || v > 15 || cur.isEmpty() || cur != QString::number(v)) {
        m_guard = true;
        edit->setText(QString::number(value));
        m_guard = false;
    }
}

void PaletteDialog::normalizeHexEdit(QLineEdit *edit, bool rgbOrder)
{
    QString want = rgbOrder ? rgbHex(m_plusCode) : grbHex(m_plusCode);
    if (edit->text() != want) {
        m_guard = true;
        edit->setText(want);
        m_guard = false;
    }
}

void PaletteDialog::refreshPreview()
{
    QColor c;
    QString info;
    if (m_usePlus) {
        c = CpcColours::plusToColor(m_plusCode);
        info = QString("CPC Plus %1 — G=%2 R=%3 B=%4 (4 bits) — RGB 8 bits : %5, %6, %7 (n × 17)")
                   .arg(CpcColours::plusCodeString(m_plusCode))
                   .arg(CpcColours::plusG(m_plusCode))
                   .arg(CpcColours::plusR(m_plusCode))
                   .arg(CpcColours::plusB(m_plusCode))
                   .arg(c.red()).arg(c.green()).arg(c.blue());
    } else if (m_selectedCpc >= 0) {
        const CpcColours::Info &i = CpcColours::info(m_selectedCpc);
        c = CpcColours::color(m_selectedCpc);
        info = QString("CPC BASIC %1 — %2 — INKR %3 — canonique %4 — RGB ASIC %5")
                   .arg(m_selectedCpc).arg(i.name).arg(i.inkr).arg(i.canonicalHex).arg(i.asicHex);
    }
    ui->previewLabel->setStyleSheet(QString("QLabel { background-color: rgb(%1,%2,%3); border: 1px solid #303030; }")
                                    .arg(c.red()).arg(c.green()).arg(c.blue()));
    ui->previewLabel->setToolTip(info);
}

PenColour PaletteDialog::result() const
{
    if (m_usePlus)
        return PenColour::fromPlus(m_plusCode);
    if (m_selectedCpc >= 0)
        return PenColour::fromCpc(m_selectedCpc);
    return PenColour::fromPlus(m_plusCode);
}
