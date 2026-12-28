#pragma once
#include <QDialog>
#include "dsk.h"
#include "palette.h"

class QPlainTextEdit;
class QLineEdit;
class QComboBox;
class QCheckBox;
class QRadioButton;
class QTableWidget;
class QLabel;
class QStackedWidget;
class QSpinBox;

// "Informations sur un fichier" - attributes and AMSDOS header editing.
class FileInfoDialog : public QDialog {
    Q_OBJECT
public:
    FileInfoDialog(DskImage &img, const CatalogEntry &entry, bool cleanHeaders, QWidget *parent = nullptr);
    bool applied() const { return m_applied; }

private:
    void applyChanges();

    DskImage &m_img;
    CatalogEntry m_entry;
    bool m_cleanHeaders = true;
    bool m_applied = false;
    QLineEdit *m_nameEdit = nullptr;
    QLineEdit *m_userEdit = nullptr;
    QComboBox *m_typeCombo = nullptr;
    QCheckBox *m_roCheck = nullptr;
    QCheckBox *m_hiddenCheck = nullptr;
    QLineEdit *m_loadHex = nullptr;
    QLineEdit *m_loadDec = nullptr;
    QLineEdit *m_lenHex = nullptr;
    QLineEdit *m_lenDec = nullptr;
    QLineEdit *m_entryHex = nullptr;
    QLineEdit *m_entryDec = nullptr;
};

// "Voir fichier" - hex / BASIC listing / DAMS / disassembly / video memory.
class FileViewerDialog : public QDialog {
    Q_OBJECT
public:
    FileViewerDialog(const QByteArray &data, const QString &name, quint16 loadAddress, QWidget *parent = nullptr);

private:
    void render();
    void saveAs();
    void updateVideoControls();
    void updatePaletteButtons();
    void choosePaletteColour(int pen);
    QImage renderVideo() const;

    QByteArray m_data;       // without AMSDOS header
    QString m_name;
    quint16 m_load = 0;
    QPlainTextEdit *m_text = nullptr;
    QLabel *m_image = nullptr;
    QStackedWidget *m_stack = nullptr;
    QRadioButton *m_hexRadio = nullptr;
    QRadioButton *m_damsRadio = nullptr;
    QRadioButton *m_listingRadio = nullptr;
    QRadioButton *m_disasmRadio = nullptr;
    QRadioButton *m_videoRadio = nullptr;
    QCheckBox *m_wrapCheck = nullptr;
    QLineEdit *m_addrEdit = nullptr;

    // Panneau "Mode mémoire vidéo" (comme l'original ManageDsk)
    QCheckBox *m_flatCheck = nullptr;
    QRadioButton *m_mode0Radio = nullptr;
    QRadioButton *m_mode1Radio = nullptr;
    QRadioButton *m_mode2Radio = nullptr;
    QLabel *m_offsetLabel = nullptr;
    QSpinBox *m_colsSpin = nullptr;
    QSpinBox *m_linesSpin = nullptr;
    QWidget *m_videoBottomWidget = nullptr;
    QWidget *m_addrWidget = nullptr;
    QWidget *m_columnsWidget = nullptr;
    QWidget *m_linesWidget = nullptr;
    QVector<QPushButton *> m_paletteButtons;
    QVector<PenColour> m_palette; // 16 stylos : couleur CPC (27) ou CPC Plus (12 bits)
    int m_videoMode = 1;    // 0, 1 ou 2 (défaut original : Mode 1)
};

// "Voir Directory" - raw directory entries with blocks.
class DirectoryDialog : public QDialog {
    Q_OBJECT
public:
    DirectoryDialog(const DskImage &img, QWidget *parent = nullptr);

private:
    DskImage m_img;
    QTableWidget *m_table = nullptr;
    QCheckBox *m_hexCheck = nullptr;
    void refresh();
};

// "Voir secteurs" - sector list + hex dump.
class SectorDialog : public QDialog {
    Q_OBJECT
public:
    SectorDialog(const DskImage &img, QWidget *parent = nullptr);

private:
    DskImage m_img;
    QTableWidget *m_table = nullptr;
    QPlainTextEdit *m_dump = nullptr;
    void showSector(int row);
};
