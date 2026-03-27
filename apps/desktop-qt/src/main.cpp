#include "mainwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QPalette>
#include <QStyleFactory>
#include <QtWebEngine/QtWebEngine>

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QtWebEngine::initialize();
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Virtual Machine Manager"));
    app.setOrganizationName(QStringLiteral("and_vm"));
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QPalette palette;
    palette.setColor(QPalette::Window, QColor(QStringLiteral("#0f1318")));
    palette.setColor(QPalette::WindowText, QColor(QStringLiteral("#e5e7eb")));
    palette.setColor(QPalette::Base, QColor(QStringLiteral("#111827")));
    palette.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#151b23")));
    palette.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#111827")));
    palette.setColor(QPalette::ToolTipText, QColor(QStringLiteral("#f8fafc")));
    palette.setColor(QPalette::Text, QColor(QStringLiteral("#e5e7eb")));
    palette.setColor(QPalette::Button, QColor(QStringLiteral("#1a1f27")));
    palette.setColor(QPalette::ButtonText, QColor(QStringLiteral("#f8fafc")));
    palette.setColor(QPalette::BrightText, QColor(QStringLiteral("#ffffff")));
    palette.setColor(QPalette::Highlight, QColor(QStringLiteral("#2563eb")));
    palette.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#ffffff")));
    palette.setColor(QPalette::Link, QColor(QStringLiteral("#60a5fa")));
    app.setPalette(palette);

    app.setStyleSheet(QStringLiteral(R"QSS(
        QWidget {
            background:#0f1318;
            color:#e5e7eb;
            selection-background-color:#2563eb;
            selection-color:#ffffff;
            font-size:13px;
            font-family:"Noto Sans CJK SC","Source Han Sans SC","Microsoft YaHei","WenQuanYi Micro Hei","PingFang SC","Hiragino Sans GB","Noto Sans",sans-serif;
        }
        QMainWindow, QDialog {
            background:#0f1318;
        }
        QToolBar {
            background:#141922;
            border:1px solid #243041;
            spacing:6px;
            padding:6px;
        }
        QToolBar::separator {
            background:#243041;
            width:1px;
            margin:4px 6px;
        }
        QPushButton, QToolButton {
            background:#1a1f27;
            border:1px solid #2a3442;
            border-radius:8px;
            padding:7px 12px;
            color:#f8fafc;
        }
        QPushButton:hover, QToolButton:hover {
            background:#212836;
            border-color:#3b82f6;
        }
        QPushButton:pressed, QToolButton:pressed {
            background:#172033;
        }
        QPushButton:disabled, QToolButton:disabled {
            background:#11161d;
            color:#6b7280;
            border-color:#202a36;
        }
        QLineEdit, QComboBox, QSpinBox, QTextEdit, QPlainTextEdit, QListView, QAbstractSpinBox {
            background:#111827;
            border:1px solid #334155;
            border-radius:8px;
            padding:6px 8px;
            color:#f8fafc;
        }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QTextEdit:focus, QPlainTextEdit:focus, QAbstractSpinBox:focus {
            border:1px solid #3b82f6;
        }
        QComboBox::drop-down {
            subcontrol-origin: padding;
            subcontrol-position: top right;
            width:24px;
            border-left:1px solid #334155;
            background:#17202b;
            border-top-right-radius:8px;
            border-bottom-right-radius:8px;
        }
        QComboBox QAbstractItemView {
            background:#111827;
            border:1px solid #334155;
            selection-background-color:#2563eb;
        }
        QHeaderView::section {
            background:#151b23;
            color:#cbd5e1;
            border:0;
            border-right:1px solid #243041;
            border-bottom:1px solid #243041;
            padding:8px;
            font-weight:600;
        }
        QTableWidget {
            gridline-color:#223041;
            background:#0f141b;
            alternate-background-color:#121a24;
            border:1px solid #243041;
            border-radius:10px;
        }
        QTableWidget::item {
            padding:6px;
        }
        QTableWidget::item:selected {
            background:#1d4ed8;
            color:#ffffff;
        }
        QGroupBox {
            border:1px solid #243041;
            border-radius:10px;
            margin-top:14px;
            padding-top:14px;
            background:#121821;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left:12px;
            padding:0 6px;
            color:#dbeafe;
            font-weight:700;
        }
        QTabWidget::pane {
            border:1px solid #243041;
            background:#111827;
            border-radius:10px;
            top:-1px;
        }
        QTabBar::tab {
            background:#141922;
            color:#9fb0c2;
            border:1px solid #243041;
            padding:8px 14px;
            margin-right:4px;
            border-top-left-radius:8px;
            border-top-right-radius:8px;
        }
        QTabBar::tab:selected {
            background:#1d2633;
            color:#ffffff;
            border-color:#3b82f6;
        }
        QTabBar::tab:hover:!selected {
            background:#19202b;
            color:#dbeafe;
        }
        QMenu {
            background:#111827;
            color:#e5e7eb;
            border:1px solid #243041;
            padding:6px;
        }
        QMenu::item {
            padding:8px 26px 8px 26px;
            border-radius:6px;
            margin:2px 4px;
        }
        QMenu::item:selected {
            background:#1d4ed8;
            color:#ffffff;
        }
        QMenu::separator {
            height:1px;
            background:#243041;
            margin:6px 10px;
        }
        QLabel {
            background:transparent;
        }
        QCheckBox, QRadioButton {
            spacing:8px;
        }
        QScrollBar:vertical {
            background:#111827;
            width:12px;
            margin:2px;
            border-radius:6px;
        }
        QScrollBar::handle:vertical {
            background:#334155;
            min-height:24px;
            border-radius:6px;
        }
        QScrollBar::handle:vertical:hover {
            background:#475569;
        }
        QScrollBar:horizontal {
            background:#111827;
            height:12px;
            margin:2px;
            border-radius:6px;
        }
        QScrollBar::handle:horizontal {
            background:#334155;
            min-width:24px;
            border-radius:6px;
        }
        QScrollBar::handle:horizontal:hover {
            background:#475569;
        }
        QScrollBar::add-line, QScrollBar::sub-line,
        QScrollBar::add-page, QScrollBar::sub-page {
            background:none;
            border:none;
        }
        QMessageBox, QInputDialog {
            background:#0f1318;
        }
    )QSS"));

    MainWindow window;
    window.show();

    return app.exec();
}
