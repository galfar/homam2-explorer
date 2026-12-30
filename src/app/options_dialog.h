#pragma once

#include <QDialog>

#include "options.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QRadioButton;
class QSlider;
class QStackedWidget;

// Edits the options. A list on the left selects one of the pages.
class OptionsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit OptionsDialog( const Options & options, QWidget * parent = nullptr );

signals:
    // OK or Apply was pressed.
    void applied( const Options & options );

private:
    void addPage( const QString & title, QWidget * page );
    QWidget * createDataPage();
    QWidget * createUnitsPage();
    QWidget * createSoundPage();
    QWidget * createDisplayPage();

    void setOptions( const Options & options );
    Options options() const;
    void restoreDefaults();
    void apply();
    void chooseGameFolder();
    void chooseFheroes2Folder();
    void chooseColor();
    void updateFolders();
    void updateControls();

    QString _gameDir;
    QString _fheroes2Dir;
    QColor _color; // also remembered while the checkerboard is selected

    QListWidget * _categories;
    QStackedWidget * _pages;
    QLineEdit * _gameFolder;
    QRadioButton * _fheroes2Automatic;
    QRadioButton * _fheroes2Chosen;
    QLabel * _fheroes2Found;
    QLineEdit * _fheroes2Folder;
    QComboBox * _sprites;
    QSlider * _speed;
    QLabel * _speedText;
    QCheckBox * _repeat;
    QDoubleSpinBox * _pause;
    QCheckBox * _playSelected;
    QCheckBox * _playNext;
    QComboBox * _background;
    QPushButton * _colorButton;
    QCheckBox * _fit;
};
