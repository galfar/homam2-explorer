#include "options_dialog.h"

#include <algorithm>
#include <initializer_list>

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QRadioButton>
#include <QScreen>
#include <QSettings>
#include <QShowEvent>
#include <QSlider>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "elided_label.h"
#include "h2core/fheroes2_folder.h"

namespace
{
    constexpr const char * sizeKey = "window/optionsSize";
    constexpr int percentStep = 5; // the sliders count these

    // A form that keeps its rows at the top.
    QFormLayout * createForm( QWidget * page )
    {
        auto * form = new QFormLayout( page );
        form->setFieldGrowthPolicy( QFormLayout::AllNonFixedFieldsGrow );
        form->setHorizontalSpacing( 16 );
        form->setVerticalSpacing( 10 );
        return form;
    }

    QHBoxLayout * inOneRow( const std::initializer_list<QWidget *> widgets )
    {
        auto * row = new QHBoxLayout;
        row->setSpacing( 8 );
        for ( QWidget * widget : widgets ) {
            row->addWidget( widget );
        }
        return row;
    }

    // The slider shows its value next to it.
    void addPercentRow( QFormLayout * form, const QString & text, QSlider * slider, const int minimum, const int maximum )
    {
        slider->setRange( minimum / percentStep, maximum / percentStep );
        slider->setPageStep( 25 / percentStep );
        slider->setTickInterval( 25 / percentStep );
        slider->setTickPosition( QSlider::TicksBelow );
        auto * value = new QLabel;
        const auto show = [value]( const int steps ) { value->setText( QString( "%1%" ).arg( steps * percentStep ) ); };
        QObject::connect( slider, &QSlider::valueChanged, value, show );
        show( slider->value() );
        // Room for the longest text, so that the slider does not move while it is dragged.
        value->setMinimumWidth( value->fontMetrics().horizontalAdvance( "200%" ) );
        value->setAlignment( Qt::AlignRight | Qt::AlignVCenter );
        auto * label = new QLabel( text );
        label->setBuddy( slider );
        form->addRow( label, inOneRow( { slider, value } ) );
    }
}

OptionsDialog::OptionsDialog( const Options & options, QWidget * parent )
    : QDialog( parent )
    , _categories( new QListWidget )
    , _pages( new QStackedWidget )
    , _gameFolder( new QLineEdit )
    , _fheroes2Automatic( new QRadioButton( tr( "&Automatic" ) ) )
    , _fheroes2Chosen( new QRadioButton( tr( "O&ther" ) ) )
    , _fheroes2Found( new ElidedLabel )
    , _fheroes2Folder( new QLineEdit )
    , _sprites( new QComboBox )
    , _speed( new QSlider( Qt::Horizontal ) )
    , _repeat( new QCheckBox( tr( "&Repeat attacks and other single actions" ) ) )
    , _pause( new QDoubleSpinBox )
    , _playSelected( new QCheckBox( tr( "&Play sounds, music and videos when selected" ) ) )
    , _playNext( new QCheckBox( tr( "Play &music as a playlist" ) ) )
    , _soundVolume( new QSlider( Qt::Horizontal ) )
    , _musicVolume( new QSlider( Qt::Horizontal ) )
    , _soundFontAutomatic( new QRadioButton( tr( "&Automatic" ) ) )
    , _soundFontChosen( new QRadioButton( tr( "O&ther" ) ) )
    , _soundFontFound( new ElidedLabel )
    , _soundFont( new QLineEdit )
    , _midiTitles( new QComboBox )
    , _background( new QComboBox )
    , _colorButton( new QPushButton( tr( "&Color…" ) ) )
    , _fit( new QCheckBox( tr( "&Fit pictures into the view" ) ) )
    , _naming( new QComboBox )
    , _namingExample( new QLabel )
    , _sheets( new QComboBox )
    , _cells( new QComboBox )
{
    setWindowTitle( tr( "Options" ) );
    const QSize size = QSettings().value( sizeKey ).toSize();
    resize( ( size.isValid() ? size : QSize( 780, 380 ) ).boundedTo( screen()->availableSize() ) );

    addPage( tr( "Game data" ), createDataPage() );
    addPage( tr( "Units" ), createUnitsPage() );
    addPage( tr( "Sound and music" ), createSoundPage() );
    addPage( tr( "Display" ), createDisplayPage() );
    addPage( tr( "Export" ), createExportPage() );
    _categories->setFixedWidth( 140 );
    connect( _categories, &QListWidget::currentRowChanged, _pages, &QStackedWidget::setCurrentIndex );
    _categories->setCurrentRow( 0 );

    auto * buttons = new QDialogButtonBox( QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply | QDialogButtonBox::RestoreDefaults );
    connect( buttons, &QDialogButtonBox::accepted, this, [this]() {
        accept();
        emit applied( this->options() );
    } );
    connect( buttons, &QDialogButtonBox::rejected, this, &QDialog::reject );
    connect( buttons->button( QDialogButtonBox::Apply ), &QPushButton::clicked, this, &OptionsDialog::apply );
    connect( buttons->button( QDialogButtonBox::RestoreDefaults ), &QPushButton::clicked, this, &OptionsDialog::restoreDefaults );

    auto * middle = new QHBoxLayout;
    middle->addWidget( _categories );
    middle->addWidget( _pages, 1 );
    auto * layout = new QVBoxLayout( this );
    layout->addLayout( middle, 1 );
    layout->addWidget( buttons );

    setOptions( options );
}

void OptionsDialog::addPage( const QString & title, QWidget * page )
{
    _categories->addItem( title );
    _pages->addWidget( page );
}

QWidget * OptionsDialog::createDataPage()
{
    auto * page = new QWidget;
    auto * form = createForm( page );

    // The buttons check what is chosen, so there is no way to type something else.
    _gameFolder->setObjectName( "gameFolder" );
    _gameFolder->setReadOnly( true );
    auto * chooseGame = new QPushButton( tr( "C&hoose…" ) );
    chooseGame->setObjectName( "chooseGameFolder" );
    connect( chooseGame, &QPushButton::clicked, this, &OptionsDialog::chooseGameFolder );
    form->addRow( tr( "Game folder" ), inOneRow( { _gameFolder, chooseGame } ) );

    _fheroes2Automatic->setObjectName( "fheroes2Automatic" );
    _fheroes2Chosen->setObjectName( "fheroes2Chosen" );
    _fheroes2Folder->setReadOnly( true );
    auto * chooseFheroes2 = new QPushButton( tr( "Ch&oose…" ) );
    chooseFheroes2->setObjectName( "chooseFheroes2Folder" );
    connect( chooseFheroes2, &QPushButton::clicked, this, &OptionsDialog::chooseFheroes2Folder );
    connect( _fheroes2Chosen, &QRadioButton::clicked, this, [this]() {
        if ( _fheroes2Dir.isEmpty() ) {
            chooseFheroes2Folder();
        }
    } );
    _fheroes2Found->setObjectName( "fheroes2Found" );
    // The SoundFont can come from there.
    connect( _fheroes2Chosen, &QRadioButton::toggled, this, &OptionsDialog::updateFolders );
    QHBoxLayout * automatic = inOneRow( { _fheroes2Automatic, _fheroes2Found } );
    automatic->setStretch( 1, 1 );
    form->addRow( tr( "fheroes2 folder" ), automatic );
    form->addRow( QString{}, inOneRow( { _fheroes2Chosen, _fheroes2Folder, chooseFheroes2 } ) );

    auto * hint = new QLabel( tr( "fheroes2 is optional. Its maps, and those made with its map editor, are shown in the Maps tab." ) );
    hint->setWordWrap( true );
    form->addRow( QString{}, hint );
    return page;
}

QWidget * OptionsDialog::createUnitsPage()
{
    auto * page = new QWidget;
    auto * form = createForm( page );

    _sprites->setObjectName( "sprites" );
    _sprites->addItem( tr( "Corrected if fheroes2 is installed" ), static_cast<int>( Options::Version::Automatic ) );
    _sprites->addItem( tr( "Original" ), static_cast<int>( Options::Version::Original ) );
    _sprites->addItem( tr( "Corrected by fheroes2" ), static_cast<int>( Options::Version::Corrected ) );
    form->addRow( tr( "&Sprites" ), _sprites );

    _speed->setObjectName( "speed" );
    addPercentRow( form, tr( "Animation s&peed" ), _speed, Options::minimumSpeed, Options::maximumSpeed );

    _repeat->setObjectName( "repeat" );
    connect( _repeat, &QCheckBox::toggled, this, &OptionsDialog::updateControls );
    form->addRow( QString{}, _repeat );

    _pause->setObjectName( "pause" );
    _pause->setRange( 0, Options::maximumPauseMs / 1000.0 );
    _pause->setDecimals( 1 );
    _pause->setSingleStep( 0.1 );
    _pause->setSuffix( tr( " s" ) );
    _pause->setSizePolicy( QSizePolicy::Fixed, QSizePolicy::Fixed );
    form->addRow( tr( "Pa&use before repeating" ), _pause );
    return page;
}

QWidget * OptionsDialog::createSoundPage()
{
    auto * page = new QWidget;
    auto * form = createForm( page );

    _playSelected->setObjectName( "playSelected" );
    form->addRow( _playSelected );
    _playNext->setObjectName( "playNext" );
    form->addRow( _playNext );

    auto * hint = new QLabel( tr( "When a piece of music ends, the next one in its group starts. \"Repeat\" in the Music tab repeats a single one instead." ) );
    hint->setWordWrap( true );
    form->addRow( hint );

    _soundVolume->setObjectName( "soundVolume" );
    _soundVolume->setToolTip( tr( "Of the sounds of units and videos too" ) );
    addPercentRow( form, tr( "&Sound volume" ), _soundVolume, 0, 100 );
    _musicVolume->setObjectName( "musicVolume" );
    addPercentRow( form, tr( "Mus&ic volume" ), _musicVolume, 0, 100 );

    _soundFontAutomatic->setObjectName( "soundFontAutomatic" );
    _soundFontChosen->setObjectName( "soundFontChosen" );
    _soundFontFound->setObjectName( "soundFontFound" );
    _soundFont->setReadOnly( true );
    auto * choose = new QPushButton( tr( "C&hoose…" ) );
    choose->setObjectName( "chooseSoundFont" );
    connect( choose, &QPushButton::clicked, this, &OptionsDialog::chooseSoundFont );
    connect( _soundFontChosen, &QRadioButton::clicked, this, [this]() {
        if ( _soundFontFile.isEmpty() ) {
            chooseSoundFont();
        }
    } );
    QHBoxLayout * automatic = inOneRow( { _soundFontAutomatic, _soundFontFound } );
    automatic->setStretch( 1, 1 );
    form->addRow( tr( "SoundFont for MIDI" ), automatic );
    form->addRow( QString{}, inOneRow( { _soundFontChosen, _soundFont, choose } ) );

    auto * fontHint = new QLabel( tr( "It has the instruments that MIDI music is played with. The one of fheroes2 is made for this game. Without it, those of the system are used." ) );
    fontHint->setWordWrap( true );
    form->addRow( QString{}, fontHint );

    _midiTitles->setObjectName( "midiTitles" );
    _midiTitles->addItem( tr( "As in fheroes2 if it is installed" ), static_cast<int>( Options::Version::Automatic ) );
    _midiTitles->addItem( tr( "As in the original game" ), static_cast<int>( Options::Version::Original ) );
    _midiTitles->addItem( tr( "As in fheroes2" ), static_cast<int>( Options::Version::Corrected ) );
    _midiTitles->setToolTip( tr( "fheroes2 plays the MIDI music of The Succession Wars in other castles than the game does" ) );
    form->addRow( tr( "MIDI castle tit&les" ), _midiTitles );
    return page;
}

QWidget * OptionsDialog::createDisplayPage()
{
    auto * page = new QWidget;
    auto * form = createForm( page );

    _background->setObjectName( "background" );
    _background->addItem( tr( "Checkerboard" ) );
    _background->addItem( tr( "One color" ) );
    _colorButton->setObjectName( "color" );
    connect( _background, &QComboBox::currentIndexChanged, this, &OptionsDialog::updateControls );
    connect( _colorButton, &QPushButton::clicked, this, &OptionsDialog::chooseColor );
    auto * label = new QLabel( tr( "&Background" ) );
    label->setBuddy( _background );
    QHBoxLayout * row = inOneRow( { _background, _colorButton } );
    row->setStretch( 0, 1 );
    form->addRow( label, row );

    _fit->setObjectName( "fit" );
    _fit->setToolTip( tr( "The \"Fit\" button next to the zoom is on when the program starts" ) );
    form->addRow( tr( "Zoom" ), _fit );
    return page;
}

QWidget * OptionsDialog::createExportPage()
{
    auto * page = new QWidget;
    auto * form = createForm( page );

    _naming->setObjectName( "naming" );
    _naming->addItem( tr( "Short, from the game data" ), static_cast<int>( ExportNaming::Source ) );
    _naming->addItem( tr( "Tab and path in the tree" ), static_cast<int>( ExportNaming::TreePath ) );
    _naming->addItem( tr( "Folders like in the tree" ), static_cast<int>( ExportNaming::TreeFolders ) );
    connect( _naming, &QComboBox::currentIndexChanged, this, &OptionsDialog::updateControls );
    form->addRow( tr( "File &names" ), _naming );
    _namingExample->setObjectName( "namingExample" );
    _namingExample->setWordWrap( true );
    form->addRow( QString{}, _namingExample );

    _sheets->setObjectName( "sheets" );
    _sheets->addItem( tr( "A file for each frame" ), false );
    _sheets->addItem( tr( "One sheet with all frames" ), true );
    form->addRow( tr( "&Sprites and tiles" ), _sheets );

    _cells->setObjectName( "cells" );
    _cells->addItem( tr( "As large as each frame" ), static_cast<int>( h2::CellSize::Original ) );
    _cells->addItem( tr( "All with the same height" ), static_cast<int>( h2::CellSize::SameHeight ) );
    _cells->addItem( tr( "All with the same size" ), static_cast<int>( h2::CellSize::SameSize ) );
    form->addRow( tr( "Cells of s&heets" ), _cells );

    auto * hint = new QLabel( tr( "Units are always exported as a sheet. Equal cells are for engines that need a regular grid. They fit the largest frame, and "
                                  "animations do not jump in them." ) );
    hint->setWordWrap( true );
    form->addRow( QString{}, hint );
    return page;
}

void OptionsDialog::setOptions( const Options & options )
{
    _gameDir = options.gameFolder;
    _fheroes2Dir = options.fheroes2Folder;
    ( _fheroes2Dir.isEmpty() ? _fheroes2Automatic : _fheroes2Chosen )->setChecked( true );
    _sprites->setCurrentIndex( _sprites->findData( static_cast<int>( options.sprites ) ) );
    _speed->setValue( options.animationSpeed / percentStep );
    _repeat->setChecked( options.repeatsAnimations );
    _pause->setValue( options.pauseMs / 1000.0 );
    _playSelected->setChecked( options.playsSelected );
    _playNext->setChecked( options.playsNextMusic );
    _soundVolume->setValue( options.soundVolume / percentStep );
    _musicVolume->setValue( options.musicVolume / percentStep );
    _soundFontFile = options.soundFont;
    ( _soundFontFile.isEmpty() ? _soundFontAutomatic : _soundFontChosen )->setChecked( true );
    _midiTitles->setCurrentIndex( _midiTitles->findData( static_cast<int>( options.midiTitles ) ) );
    _color = options.background.isValid() ? options.background : QColor( Qt::gray );
    _background->setCurrentIndex( options.background.isValid() ? 1 : 0 );
    _fit->setChecked( options.fitsPictures );
    _naming->setCurrentIndex( _naming->findData( static_cast<int>( options.exportNaming ) ) );
    _sheets->setCurrentIndex( _sheets->findData( options.exportsSheets ) );
    _cells->setCurrentIndex( _cells->findData( static_cast<int>( options.sheetCells ) ) );
    updateFolders();
    updateControls();
}

Options OptionsDialog::options() const
{
    Options options;
    options.gameFolder = _gameDir;
    options.fheroes2Folder = _fheroes2Chosen->isChecked() ? _fheroes2Dir : QString{};
    options.sprites = static_cast<Options::Version>( _sprites->currentData().toInt() );
    options.animationSpeed = _speed->value() * percentStep;
    options.repeatsAnimations = _repeat->isChecked();
    options.pauseMs = qRound( _pause->value() * 1000 );
    options.playsSelected = _playSelected->isChecked();
    options.playsNextMusic = _playNext->isChecked();
    options.soundVolume = _soundVolume->value() * percentStep;
    options.musicVolume = _musicVolume->value() * percentStep;
    options.soundFont = _soundFontChosen->isChecked() ? _soundFontFile : QString{};
    options.midiTitles = static_cast<Options::Version>( _midiTitles->currentData().toInt() );
    options.background = _background->currentIndex() == 0 ? QColor{} : _color;
    options.fitsPictures = _fit->isChecked();
    options.exportNaming = static_cast<ExportNaming>( _naming->currentData().toInt() );
    options.exportsSheets = _sheets->currentData().toBool();
    options.sheetCells = static_cast<h2::CellSize>( _cells->currentData().toInt() );
    return options;
}

// Of all pages. There is no default for the game folder.
void OptionsDialog::restoreDefaults()
{
    Options options;
    options.gameFolder = _gameDir;
    setOptions( options );
}

void OptionsDialog::done( const int result )
{
    QSettings().setValue( sizeKey, size() );
    QDialog::done( result );
}

// Windows would choose the place itself.
void OptionsDialog::showEvent( QShowEvent * event )
{
    QDialog::showEvent( event );
    if ( event->spontaneous() || parentWidget() == nullptr ) {
        return;
    }
    const QWidget * parent = parentWidget()->window();
    const QRect space = parent->screen()->availableGeometry();
    QRect place( QPoint{}, frameGeometry().size() );
    place.moveCenter( parent->frameGeometry().center() );
    // The parent can be partly outside of the screen.
    move( std::max( space.left(), std::min( place.left(), space.right() + 1 - place.width() ) ),
          std::max( space.top(), std::min( place.top(), space.bottom() + 1 - place.height() ) ) );
}

void OptionsDialog::apply()
{
    // Opening another game folder takes a while and lets events through.
    setEnabled( false );
    emit applied( options() );
    setEnabled( true );
}

void OptionsDialog::chooseGameFolder()
{
    const QString dir = QFileDialog::getExistingDirectory( this, tr( "Choose the game folder" ), _gameDir );
    if ( dir.isEmpty() ) {
        return;
    }
    if ( !h2::isGameDir( toPath( dir ) ) ) {
        QMessageBox::warning( this, tr( "Not a game folder" ), tr( "%1 has no file DATA/HEROES2.AGG." ).arg( QDir::toNativeSeparators( dir ) ) );
        return;
    }
    _gameDir = dir;
    updateFolders();
}

void OptionsDialog::chooseFheroes2Folder()
{
    const QString dir = QFileDialog::getExistingDirectory( this, tr( "Choose the folder of fheroes2" ), _fheroes2Dir );
    if ( !dir.isEmpty() ) {
        if ( h2::isFheroes2Dir( toPath( dir ) ) ) {
            _fheroes2Dir = dir;
            _fheroes2Chosen->setChecked( true );
        }
        else {
            QMessageBox::warning(
                this, tr( "Not a folder of fheroes2" ),
                tr( "%1 has neither maps of fheroes2 in a folder \"maps\" nor the file files/data/resurrection.h2d." ).arg( QDir::toNativeSeparators( dir ) ) );
        }
    }
    if ( _fheroes2Dir.isEmpty() ) {
        _fheroes2Automatic->setChecked( true );
    }
    updateFolders();
}

void OptionsDialog::chooseSoundFont()
{
    const QString file = QFileDialog::getOpenFileName( this, tr( "Choose a SoundFont" ), _soundFontFile, tr( "SoundFonts (*.sf2 *.sf3);;All files (*)" ) );
    if ( !file.isEmpty() ) {
        if ( h2::isSoundFont( toPath( file ) ) ) {
            _soundFontFile = file;
            _soundFontChosen->setChecked( true );
        }
        else {
            QMessageBox::warning( this, tr( "Not a SoundFont" ), tr( "%1 is not a SoundFont." ).arg( QDir::toNativeSeparators( file ) ) );
        }
    }
    if ( _soundFontFile.isEmpty() ) {
        _soundFontAutomatic->setChecked( true );
    }
    updateFolders();
}

void OptionsDialog::chooseColor()
{
    if ( const QColor color = QColorDialog::getColor( _color, this, tr( "Background" ) ); color.isValid() ) {
        _color = color;
        updateControls();
    }
}

void OptionsDialog::updateFolders()
{
    _gameFolder->setText( QDir::toNativeSeparators( _gameDir ) );
    _fheroes2Folder->setText( QDir::toNativeSeparators( _fheroes2Dir ) );
    const std::filesystem::path found = findFheroes2( _gameDir, {} );
    _fheroes2Found->setText( found.empty() ? tr( "(not found)" ) : toText( found ) );
    _fheroes2Found->setToolTip( _fheroes2Found->text() );

    _soundFont->setText( QDir::toNativeSeparators( _soundFontFile ) );
    const std::filesystem::path soundFont = findSoundFont( _gameDir, _fheroes2Chosen->isChecked() ? _fheroes2Dir : QString{} );
    _soundFontFound->setText( soundFont.empty() ? tr( "(not found)" ) : toText( soundFont ) );
    _soundFontFound->setToolTip( _soundFontFound->text() );
}

void OptionsDialog::updateControls()
{
    _pause->setEnabled( _repeat->isChecked() );

    const auto naming = static_cast<ExportNaming>( _naming->currentData().toInt() );
    const QString example = naming == ExportNaming::Source     ? "archer/archer.png"
                            : naming == ExportNaming::TreePath ? "Units - Knight - Archer/Units - Knight - Archer.png"
                                                               : "Units/Knight/Archer/Archer.png";
    _namingExample->setText( tr( "For example %1" ).arg( QDir::toNativeSeparators( example ) ) );

    QPixmap sample( _colorButton->iconSize() );
    sample.fill( _color );
    QPainter( &sample ).drawRect( sample.rect().adjusted( 0, 0, -1, -1 ) );
    _colorButton->setIcon( sample );
    _colorButton->setEnabled( _background->currentIndex() == 1 );
}
