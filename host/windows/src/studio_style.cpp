#include "studio_style.hpp"
#include "window.hpp"

#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

namespace dso::studio
{
double gridStep(double range, int target)
{
    if (!(range > 0) || !std::isfinite(range))
        return 1;
    const double raw = range / std::max(target, 1);
    const double scale = std::pow(10., std::floor(std::log10(raw)));
    const double fraction = raw / scale;
    return scale * (fraction <= 1 ? 1 : fraction <= 2 ? 2 : fraction <= 5 ? 5 : 10);
}

namespace
{
// One 24-unit drawing per symbol, rasterized at the target device scale.
QPixmap symbolPixmap(Symbol symbol, int size, QColor ink)
{
    QPixmap image(size, size);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 24., size / 24.);
    p.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const auto path = [&p](std::initializer_list<QPointF> points) {
        p.drawPolyline(points.begin(), static_cast<int>(points.size()));
    };
    switch (symbol)
    {
    case Symbol::Scope:
        p.setPen(Qt::NoPen);
        p.setBrush(signal);
        p.drawRoundedRect(QRectF(0, 0, 24, 24), 5, 5);
        p.setPen(QPen(canvas, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        path({{3, 14}, {7, 14}, {7, 6}, {13, 6}, {13, 18}, {17, 18}, {17, 10}, {21, 10}});
        break;
    case Symbol::Refresh:
        p.drawArc(QRectF(4, 4, 16, 16), 40 * 16, 284 * 16);
        path({{14, 7}, {19, 7}, {19, 2}});
        break;
    case Symbol::Play:
        p.setBrush(ink);
        p.drawPolygon(QPolygonF{{6, 4}, {19, 12}, {6, 20}});
        break;
    case Symbol::Stop:
        p.fillRect(QRectF(5, 5, 14, 14), ink);
        break;
    case Symbol::Single:
        path({{2, 17}, {8, 17}, {8, 6}, {16, 6}, {16, 17}, {22, 17}});
        break;
    case Symbol::Repeat:
        path({{3, 11}, {3, 7}, {19, 7}, {16, 4}});
        path({{21, 13}, {21, 17}, {5, 17}, {8, 20}});
        break;
    case Symbol::Download:
        p.drawLine(12, 3, 12, 15);
        path({{7, 10}, {12, 15}, {17, 10}});
        path({{4, 16}, {4, 20}, {20, 20}, {20, 16}});
        break;
    case Symbol::Cancel:
        p.drawLine(5, 5, 19, 19);
        p.drawLine(5, 19, 19, 5);
        break;
    case Symbol::Fit:
        for (int i = 0; i < 4; ++i)
        {
            path({{4, 9}, {4, 4}, {9, 4}});
            p.translate(24, 0);
            p.rotate(90);
        }
        break;
    case Symbol::Cursors:
        p.drawLine(5, 3, 5, 21);
        p.drawLine(19, 3, 19, 21);
        p.drawLine(8, 12, 16, 12);
        break;
    case Symbol::Freeze:
        p.fillRect(QRectF(6, 4, 4, 16), ink);
        p.fillRect(QRectF(14, 4, 4, 16), ink);
        break;
    case Symbol::Waveform:
    {
        QPainterPath wave;
        wave.moveTo(2, 12);
        wave.cubicTo(5, -1, 9, 1, 12, 12);
        wave.cubicTo(15, 23, 19, 25, 22, 12);
        p.drawPath(wave);
        break;
    }
    case Symbol::Spectrum:
        p.drawLine(4, 14, 4, 20);
        p.drawLine(9, 4, 9, 20);
        p.drawLine(14, 12, 14, 20);
        p.drawLine(19, 9, 19, 20);
        break;
    }
    return image;
}
} // namespace

QIcon icon(Symbol symbol)
{
    QIcon result;
    const auto ink = symbol == Symbol::Waveform ? signal
                     : symbol == Symbol::Spectrum ? mint
                     : symbol == Symbol::Play ? canvas : QColor(215, 224, 230);
    for (int size : {16, 24, 32, 48, 64})
    {
        result.addPixmap(symbolPixmap(symbol, size, ink));
        result.addPixmap(symbolPixmap(symbol, size, QColor(121, 134, 144)), QIcon::Disabled);
    }
    return result;
}
} // namespace dso::studio

void dso::MainWindow::applyStudioStyle()
{
    auto colors = palette();
    colors.setColor(QPalette::Button, QColor(39, 48, 54));
    colors.setColor(QPalette::ButtonText, QColor(200, 213, 221));
    colors.setColor(QPalette::Text, QColor(220, 228, 234));
    colors.setColor(QPalette::Base, QColor(19, 24, 27));
    setPalette(colors);
    setStyleSheet(QStringLiteral(R"QSS(
        QWidget { color:#e7edf1; font-family:"Segoe UI"; font-size:10pt; }
        QMainWindow, QDialog, QWidget#workspace, QTabWidget::pane, QScrollArea, QWidget#rail {
            background:#191e22; border:0;
        }
        QFrame#header { background:#15191c; border-bottom:1px solid #343b41; }
        QLabel#brand { font-size:14pt; font-weight:600; color:#f8fafb; }
        QMenuBar { background:transparent; }
        QMenuBar::item { padding:5px 10px; background:transparent; color:#c2cbd1; }
        QMenuBar::item:selected, QMenu::item:selected { background:#343e45; color:white; }
        QMenu, QComboBox QAbstractItemView, QToolTip {
            color:#e6edf2; background:#242b31; border:1px solid #46535e;
            selection-background-color:#36484e; selection-color:white; padding:4px;
        }
        QMenu::item { padding:6px 26px; }
        QMenu::separator { background:#3d454b; height:1px; margin:4px; }
        QFrame#transport { background:#20262b; border-bottom:1px solid #333b41; }
        QFrame#card { background:#191e22; border-top:1px solid #353d43; }
        QFrame#plotTools { border:0; background:#191e22; }
        QFrame#rule { background:#3c454c; }
        QLabel { background:transparent; }
        QLabel#caption, QLabel#holdGuidance, QLabel#captureFields, QLabel#spectrumSummary,
        QLabel#currentInstrumentSettings { color:#acb9c3; font-size:9pt; }
        QLabel#captureMetadata { color:#e1e8ec; font-size:9pt; }
        QLabel#section { color:#b6c4cd; font-size:8pt; font-weight:700; letter-spacing:1px; }
        QLabel#captureSource, QLabel#measurementQuality { color:#ffcf57; font-size:9pt; }
        QLabel[metricValue="true"], QLabel#cursorDelta { font-family:Consolas; color:#eff6fa; }
        QLabel#statusBadge { color:#adb8bf; font-size:8pt; font-weight:600; letter-spacing:1px; }
        QLabel#statusBadge[connected="true"], QLabel#liveTiming { color:#5cdfc3; }
        QTabBar::tab { background:#191e22; color:#aab7bf; border-bottom:2px solid transparent;
            padding:8px 13px; font-size:10pt; font-weight:600; }
        QTabBar::tab:hover { color:white; background:#22292f; }
        QTabBar::tab:selected { color:#f3f6f7; border-bottom-color:#ffcf57; }
        QTabWidget#analysisTabs[spectral="true"] QTabBar::tab:selected, QTabWidget#sidebarTabs QTabBar::tab:selected { border-bottom-color:#5cdfc3; }
        QComboBox, QSpinBox, QDoubleSpinBox {
            background:#101518; border:1px solid #424e57; border-radius:4px;
            padding:3px 7px; min-height:22px; selection-background-color:#355961;
        }
        QComboBox:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled {
            color:#85929c; background:#171b20; border-color:#30393f;
        }
        QPushButton, QToolButton {
            background:#2b3339; border:1px solid #414b52; border-radius:4px;
            padding:4px 10px; min-height:20px; font-weight:600;
        }
        QToolButton { font-size:9pt; padding:2px 6px; border-color:transparent; background:transparent; }
        QPushButton:hover, QToolButton:hover { background:#374249; border-color:#657680; }
        QPushButton:pressed, QToolButton:pressed { background:#121619; }
        QPushButton:checked, QToolButton:checked { color:#93f6dd; background:#213b39; border-color:#417a71; }
        QPushButton[accent="primary"] { background:#5cdfc3; border-color:#5cdfc3; color:#101718; }
        QPushButton[accent="primary"]:hover { background:#85f2d9; }
        QPushButton[accent="danger"] { color:#ffafa2; border-color:#97594d; }
        QPushButton:disabled, QPushButton[accent]:disabled {
            background:#20262b; color:#85939f; border-color:#333d45;
        }
        QToolButton:disabled { color:#77848d; }
        QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QPushButton:focus,
        QToolButton:focus { border-color:#5cdfc3; }
        QFrame#readouts { background:#14191c; border-top:1px solid #364047; }
        QLabel#reading { font-family:Consolas; color:#f5f7f8; }
        QProgressBar { background:#252d32; border:0; text-align:center; font-size:9pt; color:#e7f2ef; }
        QProgressBar::chunk { background:#255d54; }
        QStatusBar { background:#14181b; border-top:1px solid #333b42; }
        QStatusBar::item { border:0; }
        QLabel#statusMessage { color:#b6c1ca; padding:3px 8px; font-size:9pt; }
        QScrollBar:vertical { background:#191e22; width:8px; margin:0; }
        QScrollBar::handle:vertical { background:#45525b; min-height:30px; border-radius:3px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:none; }
    )QSS"));
}
