#include "options_dialog.h"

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
#include <QSlider>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "h2core/fheroes2_folder.h"

namespace
{
    constexpr int speedStep = 5; // in percent, the slider counts these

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
}

OptionsDialog::OptionsDialog( const Options & options, QWidget * parent )
    : QDialog( parent )
    , _categories( new QListWidget )
    , _pages( new QStackedWidget )
    , _gameFolder( new QLineEdit )
    , _fheroes2Automatic( new QRadioButton( tr( "&Automatic" ) ) )
    , _fheroes2Chosen( new QRadioButton( tr( "O&ther" ) ) )
    , _fheroes2Found( new QLabel )
    , _fheroes2Folder( new QLineEdit )
    , _sprites( new QComboBox )
    , _speed( new QSlider( Qt::Horizontal ) )
    , _speedText( new QLabel )
    , _repeat( new QCheckBox( tr( "&Repeat attacks and other single actions" ) ) )
    , _pause( new QDoubleSpinBox )
    , _playSelected( new QCheckBox( tr( "&Play sounds, music and videos when selected" ) ) )
    , _playNext( new QCheckBox( tr( "Play &music as a playlist" ) ) )
    , _background( new QComboBox )
    , _colorButton( new QPushButton( tr( "&Color…" ) ) )
    , _fit( new QCheckBox( tr( "&Fit pictures into the view" ) ) )
{
    setWindowTitle( tr( "Options" ) );
    resize( 640, 360 );

    addPage( tr( "Game data" ), createDataPage() );
    addPage( tr( "Units" ), createUnitsPage() );
    addPage( tr( "Sound and music" ), createSoundPage() );
    addPage( tr( "Display" ), createDisplayPage() );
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
    // A long path must not make the dialog wider.
    _fheroes2Found->setSizePolicy( QSizePolicy::Ignored, QSizePolicy::Preferred );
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
    _sprites->addItem( tr( "Corrected if fheroes2 is installed" ), static_cast<int>( Options::Sprites::Automatic ) );
    _sprites->addItem( tr( "Original" ), static_cast<int>( Options::Sprites::Original ) );
    _sprites->addItem( tr( "Corrected by fheroes2" ), static_cast<int>( Options::Sprites::Corrected ) );
    form->addRow( tr( "&Sprites" ), _sprites );

    _speed->setObjectName( "speed" );
    _speed->setRange( Options::minimumSpeed / speedStep, Options::maximumSpeed / speedStep );
    _speed->setPageStep( 25 / speedStep );
    _speed->setTickInterval( 25 / speedStep );
    _speed->setTickPosition( QSlider::TicksBelow );
    // Room for the longest text, so that the slider does not move while it is dragged.
    _speedText->setMinimumWidth( _speedText->fontMetrics().horizontalAdvance( "200%" ) );
    _speedText->setAlignment( Qt::AlignRight | Qt::AlignVCenter );
    connect( _speed, &QSlider::valueChanged, this, &OptionsDialog::updateControls );
    auto * speedLabel = new QLabel( tr( "Animation s&peed" ) );
    speedLabel->setBuddy( _speed );
    form->addRow( speedLabel, inOneRow( { _speed, _speedText } ) );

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

void OptionsDialog::setOptions( const Options & options )
{
    _gameDir = options.gameFolder;
    _fheroes2Dir = options.fheroes2Folder;
    ( _fheroes2Dir.isEmpty() ? _fheroes2Automatic : _fheroes2Chosen )->setChecked( true );
    _sprites->setCurrentIndex( _sprites->findData( static_cast<int>( options.sprites ) ) );
    _speed->setValue( options.animationSpeed / speedStep );
    _repeat->setChecked( options.repeatsAnimations );
    _pause->setValue( options.pauseMs / 1000.0 );
    _playSelected->setChecked( options.playsSelected );
    _playNext->setChecked( options.playsNextMusic );
    _color = options.background.isValid() ? options.background : QColor( Qt::gray );
    _background->setCurrentIndex( options.background.isValid() ? 1 : 0 );
    _fit->setChecked( options.fitsPictures );
    updateFolders();
    updateControls();
}

Options OptionsDialog::options() const
{
    Options options;
    options.gameFolder = _gameDir;
    options.fheroes2Folder = _fheroes2Chosen->isChecked() ? _fheroes2Dir : QString{};
    options.sprites = static_cast<Options::Sprites>( _sprites->currentData().toInt() );
    options.animationSpeed = _speed->value() * speedStep;
    options.repeatsAnimations = _repeat->isChecked();
    options.pauseMs = qRound( _pause->value() * 1000 );
    options.playsSelected = _playSelected->isChecked();
    options.playsNextMusic = _playNext->isChecked();
    options.background = _background->currentIndex() == 0 ? QColor{} : _color;
    options.fitsPictures = _fit->isChecked();
    return options;
}

// Of all pages. There is no default for the game folder.
void OptionsDialog::restoreDefaults()
{
    Options options;
    options.gameFolder = _gameDir;
    setOptions( options );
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
}

void OptionsDialog::updateControls()
{
    _speedText->setText( QString( "%1%" ).arg( _speed->value() * speedStep ) );
    _pause->setEnabled( _repeat->isChecked() );

    QPixmap sample( _colorButton->iconSize() );
    sample.fill( _color );
    QPainter( &sample ).drawRect( sample.rect().adjusted( 0, 0, -1, -1 ) );
    _colorButton->setIcon( sample );
    _colorButton->setEnabled( _background->currentIndex() == 1 );
}
