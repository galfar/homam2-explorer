#pragma once

#include <QWidget>

// What the main window needs to know about a tab.
class Browser : public QWidget
{
    Q_OBJECT

public:
    using QWidget::QWidget;

    // Asks where to save the selected item.
    virtual void exportSelection() = 0;
};
