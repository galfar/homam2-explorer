#pragma once

#include <QDialog>

#include "options.h"

class ElidedLabel;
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

// Edits the options. A list on the left selects one of the pages. Remembers its size, and opens in the middle of its parent.
class OptionsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit OptionsDialog( const Options & options, QWidget * parent = nullptr );

signals:
    // OK or Apply was pressed.
    void applied( const Options & options );

protected:
    // Called however the dialog is closed.
    void done( int result ) override;

    void showEvent( QShowEvent * event ) override;

private:
    void addPage( const QString & title, QWidget * page );
    QWidget * createDataPage();
    QWidget * createUnitsPage();
    QWidget * createSoundPage();
    QWidget * createDisplayPage();
    QWidget * createExportPage();

    void setOptions( const Options & options );
    Options options() const;
    void restoreDefaults();
    void apply();
    void chooseGameFolder();
    void chooseFheroes2Folder();
    void chooseSoundFont();
    void chooseColor();
    void updateFolders();
    void updateControls();

    QString _gameDir;
    QString _fheroes2Dir;
    QString _soundFontFile;
    QColor _color; // also remembered while the checkerboard is selected

    QListWidget * _categories;
    QStackedWidget * _pages;
    QLineEdit * _gameFolder;
    QRadioButton * _fheroes2Automatic;
    QRadioButton * _fheroes2Chosen;
    ElidedLabel * _fheroes2Found;
    QLineEdit * _fheroes2Folder;
    QComboBox * _sprites;
    QSlider * _speed;
    QCheckBox * _repeat;
    QDoubleSpinBox * _pause;
    QCheckBox * _playSelected;
    QCheckBox * _playNext;
    QSlider * _soundVolume;
    QSlider * _musicVolume;
    QRadioButton * _soundFontAutomatic;
    QRadioButton * _soundFontChosen;
    ElidedLabel * _soundFontFound;
    QLineEdit * _soundFont;
    QComboBox * _midiTitles;
    QComboBox * _background;
    QPushButton * _colorButton;
    QCheckBox * _fit;
    QComboBox * _naming;
    QLabel * _namingExample;
    QComboBox * _sheets;
    QComboBox * _cells;
};
