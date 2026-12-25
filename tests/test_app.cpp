#include <iostream>

#include <QApplication>
#include <QDir>
#include <QLineEdit>
#include <QPixmap>
#include <QSlider>
#include <QTabWidget>
#include <QTreeWidget>

#include "check.h"
#include "gallery.h"
#include "image_browser.h"
#include "main_window.h"

namespace
{
    QTreeWidgetItem * findItem( const QTreeWidget * tree, const QString & text )
    {
        const QList<QTreeWidgetItem *> found = tree->findItems( text, Qt::MatchContains | Qt::MatchRecursive );
        return found.isEmpty() ? nullptr : found.front();
    }

    void capture( MainWindow & window, const QString & name )
    {
        QApplication::processEvents();
        CHECK( window.grab().save( "test_app_images/" + name + ".png" ) );
    }

    // Selects the item whose text contains 'text' and captures the window.
    QTreeWidgetItem * select( MainWindow & window, const ImageBrowser * browser, const QString & text, const QString & name )
    {
        QTreeWidgetItem * item = findItem( browser->tree(), text );
        CHECK( item != nullptr );
        if ( item != nullptr ) {
            browser->tree()->setCurrentItem( item );
            capture( window, name );
        }
        return item;
    }
}

int main( int argc, char ** argv )
{
    QApplication app( argc, argv );
    QDir().mkpath( "test_app_images" );

    MainWindow window;
    window.setAttribute( Qt::WA_DontShowOnScreen );
    window.show();
    capture( window, "start" );

    const QString dir = qEnvironmentVariable( "HOMM2_DIR" );
    if ( dir.isEmpty() ) {
        std::cout << "HOMM2_DIR is not set, only the start page was tested\n";
        return failures == 0 ? 77 : 1;
    }

    CHECK( window.openGameFolder( dir ) );
    select( window, window.sprites(), "Units", "group" );
    select( window, window.sprites(), "Sorceress", "race" );

    if ( QTreeWidgetItem * phoenix = select( window, window.sprites(), "PHOENIX.ICN", "file" ) ) {
        CHECK( phoenix->childCount() == 48 );

        // Thumbnails have a sensible size and do not overlap.
        auto * gallery = window.sprites()->findChild<Gallery *>();
        CHECK( gallery->model()->rowCount() == 48 );
        const QRect first = gallery->visualRect( gallery->model()->index( 0, 0 ) );
        const QRect second = gallery->visualRect( gallery->model()->index( 1, 0 ) );
        CHECK( first.width() >= 64 && first.height() >= 64 );
        CHECK( !first.intersects( second ) );

        // Zooming scales the cards, and the slider keeps the gallery and the single image apart.
        auto * slider = window.sprites()->findChild<QSlider *>( QString(), Qt::FindChildrenRecursively );
        slider->setValue( slider->value() * 2 );
        CHECK( gallery->zoom() == 200 );
        CHECK( gallery->visualRect( gallery->model()->index( 0, 0 ) ).width() == 2 * first.width() );
        capture( window, "file_zoomed" );
        slider->setValue( slider->value() / 2 );
        CHECK( gallery->zoom() == 100 );

        window.sprites()->tree()->setCurrentItem( phoenix->child( 1 ) );
        capture( window, "frame" );
    }

    auto * filter = window.sprites()->findChild<QLineEdit *>();
    filter->setText( "phoenix" );
    CHECK( !findItem( window.sprites()->tree(), "PHOENIX.ICN" )->isHidden() );
    CHECK( findItem( window.sprites()->tree(), "UNICORN.ICN" )->isHidden() );
    filter->clear();
    CHECK( !findItem( window.sprites()->tree(), "UNICORN.ICN" )->isHidden() );

    window.findChild<QTabWidget *>()->setCurrentWidget( window.tiles() );
    if ( QTreeWidgetItem * terrain = select( window, window.tiles(), "GROUND32.TIL", "tiles" ) ) {
        CHECK( terrain->childCount() == 432 );
    }

    // Opening the folder again replaces everything the browsers refer to.
    CHECK( window.openGameFolder( dir ) );
    capture( window, "reopened" );

    return failures == 0 ? 0 : 1;
}
