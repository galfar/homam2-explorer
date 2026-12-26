#include "export_dialog.h"

#include <exception>

#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QObject>
#include <QProgressDialog>
#include <QSettings>

#include "timing.h"

namespace
{
    constexpr const char * folderKey = "exportFolder";
}

QString lastExportFolder()
{
    const QString dir = QSettings().value( folderKey ).toString();
    return !dir.isEmpty() && QDir( dir ).exists() ? dir : QString{};
}

void setLastExportFolder( const QString & dir )
{
    QSettings().setValue( folderKey, dir );
}

void exportToFolder( QWidget * parent, const QString & title, const size_t itemCount,
                     const std::function<void( size_t, const std::filesystem::path & )> & exportItem )
{
    const QString dir = QFileDialog::getExistingDirectory( parent, title, lastExportFolder() );
    if ( dir.isEmpty() ) {
        return;
    }
    setLastExportFolder( dir );
    const std::filesystem::path path = QFileInfo( dir ).filesystemFilePath();

    QProgressDialog progress( QObject::tr( "Exporting…" ), QObject::tr( "Cancel" ), 0, static_cast<int>( itemCount ), parent );
    progress.setWindowModality( Qt::WindowModal );

    QElapsedTimer timer;
    timer.start();
    QStringList errors;
    size_t done = 0;
    for ( size_t i = 0; i < itemCount && !progress.wasCanceled(); ++i ) {
        try {
            const StepTiming timing( QString( "Export item %1" ).arg( i + 1 ) );
            exportItem( i, path );
            ++done;
        }
        catch ( const std::exception & error ) {
            errors << QString::fromStdString( error.what() );
            qWarning().noquote() << "Not exported:" << errors.last();
        }
        progress.setValue( static_cast<int>( i ) + 1 );
    }
    qInfo().noquote() << "Exported" << done << "of" << itemCount << "items to" << QDir::toNativeSeparators( dir ) << "in" << elapsedText( timer );
    if ( !errors.isEmpty() ) {
        QMessageBox::warning( parent, QObject::tr( "Some items were not exported" ), errors.mid( 0, 10 ).join( '\n' ) );
    }
}
