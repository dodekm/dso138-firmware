#include "waveform.hpp"
#include "studio_style.hpp"
#include "window_format.hpp"
#include "capture_model.hpp"
#include "instrument_codes.hpp"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <limits>

namespace dso
{
namespace
{
constexpr double minimumSpan = 1e-12;

QString timeLabel(double seconds)
{
    const double a = std::abs(seconds);
    if (a == 0.0)
        return QStringLiteral("0");
    if (a < 1e-6)
        return QString::number(seconds * 1e9, 'g', 4) + QStringLiteral(" ns");
    if (a < 1e-3)
        return QString::number(seconds * 1e6, 'g', 4) + QStringLiteral(" µs");
    if (a < 1.0)
        return QString::number(seconds * 1e3, 'g', 4) + QStringLiteral(" ms");
    return QString::number(seconds, 'g', 4) + QStringLiteral(" s");
}
QString voltageLabel(double uv)
{
    const double a = std::abs(uv);
    if (a == 0)
        return QStringLiteral("0 V");
    if (a >= 1e6)
        return QString::number(uv / 1e6, 'g', 4) + QStringLiteral(" V");
    if (a >= 1e3)
        return QString::number(uv / 1e3, 'g', 4) + QStringLiteral(" mV");
    return QString::number(uv, 'g', 4) + QStringLiteral(" µV");
}
QString deltaVoltageLabel(double uv)
{
    const double a = std::abs(uv);
    const QString prefix = uv > 0 ? QStringLiteral("+") : QString();
    if (a >= 1e6)
        return prefix + QString::number(uv / 1e6, 'g', 4) + QStringLiteral(" V");
    if (a >= 1e3)
        return prefix + QString::number(uv / 1e3, 'g', 4) + QStringLiteral(" mV");
    return prefix + QString::number(uv, 'g', 4) + QStringLiteral(" µV");
}
std::size_t nearestSample(const Capture &capture, double time)
{
    const auto &m = capture.metadata;
    if (m.divider == 0 || m.timerHz == 0 || !std::isfinite(time))
        return 0;
    const auto end = capture.raw.size() - 1;
    const double index = std::clamp(time * m.timerHz / m.divider + m.pretrigger,
                                    0.0, static_cast<double>(end));
    const auto left = static_cast<std::size_t>(index);
    const auto right = std::min(left + 1, end);
    return std::abs(sampleTime(m, right) - time) < std::abs(sampleTime(m, left) - time)
               ? right
               : left;
}
} // namespace

struct WaveformWidget::PlotArea
{
    QRectF rect;
};

WaveformWidget::WaveformWidget(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(320, 220);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAutoFillBackground(false);
    setAttribute(Qt::WA_OpaquePaintEvent);
}

void WaveformWidget::setCapture(std::shared_ptr<const Capture> capture, ViewPolicy view)
{
    bool preserve = false;
    if (view == ViewPolicy::Preserve && capture_ && capture)
    {
        const auto &previous = capture_->metadata;
        const auto &next = capture->metadata;
        preserve = previous.count == next.count && previous.pretrigger == next.pretrigger &&
                   previous.timerHz == next.timerHz && previous.divider == next.divider &&
                   previous.extendedSettingsValid == next.extendedSettingsValid &&
                   previous.timebaseIndex == next.timebaseIndex &&
                   previous.coupling == next.coupling &&
                   previous.microvoltsPerDivision == next.microvoltsPerDivision &&
                   previous.calibrationKind == next.calibrationKind &&
                   previous.zeroCodeQ16 == next.zeroCodeQ16 && previous.gainQ16 == next.gainQ16 &&
                   previous.gainShift == next.gainShift;
    }
    capture_ = std::move(capture);
    if (preserve)
    {
        updateCursorDelta();
        update();
    }
    else
    {
        fit();
    }
}

void WaveformWidget::fit()
{
    if (!capture_ || capture_->raw.empty())
    {
        fullTimeStart_ = timeStart_ = 0.0;
        fullTimeSpan_ = timeSpan_ = 1.0;
        fullValueCenter_ = valueCenter_ = 0.0;
        fullValueSpan_ = valueSpan_ = 1.0;
        update();
        return;
    }
    const auto &raw = capture_->raw;
    physicalUnits_ = sampleMicrovolts(capture_->metadata, raw.front()).has_value();
    double t0 = sampleTime(capture_->metadata, 0), t1 = t0;
    double low = std::numeric_limits<double>::infinity(), high = -low;
    for (std::size_t i = 0; i < raw.size(); ++i)
    {
        const double t = sampleTime(capture_->metadata, i);
        if (std::isfinite(t))
        {
            t0 = std::min(t0, t);
            t1 = std::max(t1, t);
        }
        const double value =
            physicalUnits_ ? sampleMicrovolts(capture_->metadata, raw[i]).value_or(raw[i]) : raw[i];
        low = std::min(low, value);
        high = std::max(high, value);
    }
    const double sampleDt =
        raw.size() > 1
            ? std::abs(sampleTime(capture_->metadata, 1) - sampleTime(capture_->metadata, 0))
            : 0.0;
    fullTimeStart_ = t0 - (t1 == t0 ? std::max(sampleDt, 1e-6) * .5 : 0.0);
    fullTimeSpan_ = std::max(t1 - t0, std::max(sampleDt, 1e-6));
    if (!std::isfinite(low) || !std::isfinite(high))
        low = high = 0.0;
    const double amplitude = high - low;
    const double minimumRange = physicalUnits_ ? 2000.0 : 2.0;
    fullValueCenter_ = (low + high) * .5;
    const double flatSpan = physicalUnits_ ? std::max(std::abs(high) * .24, minimumRange) : minimumRange;
    fullValueSpan_ = amplitude > 0 ? std::max(amplitude * 1.24, minimumRange) : flatSpan;
    timeStart_ = fullTimeStart_;
    timeSpan_ = fullTimeSpan_;
    valueCenter_ = fullValueCenter_;
    valueSpan_ = fullValueSpan_;
    cursorTimes_[0] = t0;
    cursorTimes_[1] = t0 + (t1 - t0) * .5;
    updateCursorDelta();
    update();
}

void WaveformWidget::setCursorsVisible(bool visible)
{
    if (cursorsVisible_ == visible)
        return;
    cursorsVisible_ = visible;
    emit cursorsVisibleChanged(visible);
    updateCursorDelta();
    update();
}
WaveformWidget::PlotArea WaveformWidget::plotArea() const
{
    return {QRectF(78, 42, std::max(1, width() - 100), std::max(1, height() - 94))};
}
double WaveformWidget::xForTime(double t, const PlotArea &a) const
{
    return a.rect.left() + (t - timeStart_) / timeSpan_ * a.rect.width();
}
double WaveformWidget::timeForX(double x, const PlotArea &a) const
{
    return timeStart_ + (x - a.rect.left()) / a.rect.width() * timeSpan_;
}
double WaveformWidget::yForValue(double uv, const PlotArea &a) const
{
    return a.rect.bottom() - (uv - (valueCenter_ - valueSpan_ * .5)) / valueSpan_ * a.rect.height();
}

void WaveformWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), studio::canvas);
    const auto a = plotArea();
    const QRectF r = a.rect;
    const double xstep = studio::gridStep(timeSpan_, std::clamp(int(r.width() / 81), 2, 14));
    const double ystep = studio::gridStep(valueSpan_, std::clamp(int(r.height() / 36), 2, 10));
    QFont axis(QStringLiteral("Consolas"));
    axis.setPixelSize(12);
    p.setFont(axis);
    // Compute grid coordinates from integer indices. Repeated floating-point
    // addition can turn an intended zero into a misleading engineering label.
    const double lowV = valueCenter_ - valueSpan_ * .5;
    const auto firstX = static_cast<qint64>(std::ceil(timeStart_ / (xstep / 5)));
    const auto firstY = static_cast<qint64>(std::ceil(lowV / (ystep / 5)));
    for (qint64 i = firstX; ; ++i)
    {
        const double t = i * (xstep / 5);
        if (t > timeStart_ + timeSpan_)
            break;
        const double x = xForTime(t, a);
        p.setPen(i % 5 == 0 ? studio::grid : studio::minorGrid);
        p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
        if (i % 5 == 0)
        {
            p.setPen(studio::muted);
            const auto left = std::clamp(x - 40, 0., width() - 80.);
            p.drawText(QRectF(left, r.bottom() + 6, 80, 18), Qt::AlignCenter, timeLabel(t));
        }
    }
    for (qint64 i = firstY; ; ++i)
    {
        const double v = i * (ystep / 5);
        if (v > lowV + valueSpan_)
            break;
        const double y = yForValue(v, a);
        p.setPen(i == 0 ? QColor(85, 97, 103) : i % 5 == 0 ? studio::grid : studio::minorGrid);
        p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
        if (i % 5 == 0)
        {
            p.setPen(i == 0 ? studio::signal : studio::muted);
            p.drawText(QRectF(1, y - 10, 67, 20), Qt::AlignRight | Qt::AlignVCenter,
                       physicalUnits_ ? voltageLabel(v) : QStringLiteral("%1 ADC").arg(v, 0, 'g', 5));
        }
    }
    p.setPen(QColor(65, 75, 82));
    p.drawRect(r);
    if (!capture_ || capture_->raw.empty())
    {
        p.setPen(studio::muted);
        p.drawText(r, Qt::AlignCenter, QStringLiteral("Open a capture or connect a scope"));
        return;
    }
    const auto &raw = capture_->raw;
    const auto &metadata = capture_->metadata;
    QPolygonF trace;
    double verticalTravel = 0.0;
    if (metadata.timerHz != 0 && metadata.divider != 0 &&
        sampleTime(metadata, 0) <= timeStart_ + timeSpan_ &&
        sampleTime(metadata, raw.size() - 1) >= timeStart_)
    {
        const auto edgeIndex = [&](double t) {
            return std::clamp(t * metadata.timerHz / metadata.divider + metadata.pretrigger,
                              0.0, static_cast<double>(raw.size() - 1));
        };
        // Keep the samples on both sides of the viewport so boundary segments
        // are still drawn up to the clip rectangle.
        const auto first = static_cast<std::size_t>(std::floor(edgeIndex(timeStart_)));
        const auto last = static_cast<std::size_t>(std::ceil(edgeIndex(timeStart_ + timeSpan_)));
        trace.reserve(static_cast<qsizetype>(last - first + 1));
        for (std::size_t i = first; i <= last; ++i)
        {
            const double value = physicalUnits_ ? sampleMicrovolts(metadata, raw[i]).value_or(raw[i])
                                                : raw[i];
            const double y = yForValue(value, a);
            if (!trace.isEmpty())
                verticalTravel += std::abs(y - trace.back().y());
            trace.append(QPointF(xForTime(sampleTime(metadata, i), a), y));
        }
    }
    p.save();
    p.setClipRect(r.adjusted(-1, -1, 1, 1));
    if (timeStart_ <= 0 && timeStart_ + timeSpan_ >= 0)
    {
        const double x = xForTime(0, a);
        p.setPen(QPen(studio::mint, 1, Qt::DashLine));
        p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
    }
    // Dense traces repeatedly cross the same pixels. Use the raster engine's
    // thin polyline path for those traces, keeping all visible raw samples.
    const bool dense = verticalTravel > 24.0 * r.height();
    if (trace.size() > 1)
    {
        p.setRenderHint(QPainter::Antialiasing, !dense);
        p.setPen(QPen(studio::signal, 0));
        if (dense)
        {
            p.drawPolyline(trace);
        }
        else
        {
            // Center two thin passes on the sample coordinates. This avoids
            // stroking hundreds of antialiased joins in the Qt raster engine.
            p.save();
            p.translate(0, -.4);
            p.drawPolyline(trace);
            p.translate(0, .8);
            p.drawPolyline(trace);
            p.restore();
        }
        p.setRenderHint(QPainter::Antialiasing, true);
    }
    else if (trace.size() == 1)
    {
        p.setPen(QPen(studio::signal, 4, Qt::SolidLine, Qt::RoundCap));
        p.drawPoint(trace.front());
    }
    if (cursorsVisible_)
    {
        for (int i = 0; i < 2; ++i)
        {
            const double x = xForTime(cursorTimes_[i], a);
            p.setPen(QPen(studio::cursor, 1.4, Qt::DashLine));
            p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
            p.setPen(studio::cursor);
            QPolygonF flag{QPointF(x, r.top()), QPointF(x + (i ? -1 : 1) * 10, r.top()),
                           QPointF(x + (i ? -1 : 1) * 6, r.top() + 10)};
            p.setBrush(studio::cursor);
            p.drawPolygon(flag);
            p.setFont(axis);
            p.drawText(QRectF(x + (i ? -22 : 8), r.top() + 2, 18, 16), Qt::AlignCenter,
                       i ? QStringLiteral("B") : QStringLiteral("A"));
        }
    }
    p.restore();
    p.setPen(studio::signal);
    QFont channel = font();
    channel.setPixelSize(12);
    channel.setWeight(QFont::DemiBold);
    p.setFont(channel);
    p.drawText(QRectF(15, 6, 60, 20), Qt::AlignVCenter, QStringLiteral("CH 1"));
    p.setFont(axis);
    p.setPen(studio::muted);
    const auto voltage = physicalUnits_ ? voltageLabel(metadata.microvoltsPerDivision) + QStringLiteral("/div")
                                        : QStringLiteral("Raw ADC");
    const auto channelInfo = QStringLiteral("%1   Input %2")
        .arg(window_format::couplingText(metadata.coupling), voltage);
    p.drawText(QRectF(r.left(), 6, r.width() / 2, 20), Qt::AlignVCenter, channelInfo);
    const auto sampling = QStringLiteral("%1   ·   %2 pts")
        .arg(window_format::rateText(metadata.divider ? double(metadata.timerHz) / metadata.divider : 0.0)).arg(raw.size());
    p.drawText(QRectF(r.center().x(), 6, r.width() / 2, 20), Qt::AlignVCenter | Qt::AlignRight, sampling);
    if (timeStart_ <= 0 && timeStart_ + timeSpan_ >= 0)
    {
        const double x = xForTime(0, a);
        const bool triggered = (metadata.flags & instrument_code::capture_flags::EdgeTriggered) != 0;
        p.setPen(Qt::NoPen);
        p.setBrush(studio::mint);
        p.drawPolygon(QPolygonF{{x - 8, r.top() - 17}, {x + 8, r.top() - 17},
                                {x + 8, r.top() - 6}, {x, r.top()}, {x - 8, r.top() - 6}});
        p.setPen(studio::canvas);
        p.setFont(channel);
        p.drawText(QRectF(x - 8, r.top() - 19, 16, 16), Qt::AlignCenter,
                   triggered ? QStringLiteral("T") : QStringLiteral("0"));
    }
    p.setFont(axis);
    p.setPen(studio::muted);
    p.drawText(QRectF(r.left(), height() - 23, r.width(), 18), Qt::AlignVCenter,
               QStringLiteral("Grid  %1  ×  %2").arg(timeLabel(xstep),
                   physicalUnits_ ? voltageLabel(ystep) : QStringLiteral("%1 ADC").arg(ystep)));
    if (cursorsVisible_)
    {
        p.setPen(studio::cursor);
        p.drawText(QRectF(r.right() - 180, height() - 23, 180, 18), Qt::AlignVCenter | Qt::AlignRight,
                   QStringLiteral("Δt  %1").arg(timeLabel(std::abs(cursorTimes_[1] - cursorTimes_[0]))));
    }
}

void WaveformWidget::mousePressEvent(QMouseEvent *e)
{
    setFocus();
    const auto a = plotArea();
    lastMouse_ = e->pos();
    if (cursorsVisible_ && e->button() == Qt::LeftButton)
    {
        const double d0 = std::abs(e->position().x() - xForTime(cursorTimes_[0], a)),
                     d1 = std::abs(e->position().x() - xForTime(cursorTimes_[1], a));
        if (std::min(d0, d1) < 14)
        {
            draggingCursor_ = d0 <= d1 ? 0 : 1;
            return;
        }
    }
    if (e->button() == Qt::LeftButton || e->button() == Qt::MiddleButton)
        panning_ = true;
}
void WaveformWidget::mouseMoveEvent(QMouseEvent *e)
{
    const auto a = plotArea();
    if (draggingCursor_ >= 0)
    {
        moveCursor(draggingCursor_, timeForX(e->position().x(), a));
        return;
    }
    if (panning_)
    {
        const QPoint delta = e->pos() - lastMouse_;
        timeStart_ -= delta.x() / a.rect.width() * timeSpan_;
        valueCenter_ += delta.y() / a.rect.height() * valueSpan_;
        lastMouse_ = e->pos();
        const double timeLimit = fullTimeSpan_ * 1000.0;
        timeStart_ = std::clamp(timeStart_, fullTimeStart_ - timeLimit,
                                fullTimeStart_ + fullTimeSpan_ + timeLimit - timeSpan_);
        const double valueLimit = fullValueSpan_ * 1000.0;
        valueCenter_ =
            std::clamp(valueCenter_, fullValueCenter_ - valueLimit, fullValueCenter_ + valueLimit);
        update();
    }
}
void WaveformWidget::mouseReleaseEvent(QMouseEvent *)
{
    draggingCursor_ = -1;
    panning_ = false;
}
void WaveformWidget::wheelEvent(QWheelEvent *e)
{
    const auto a = plotArea();
    const double factor = std::pow(.82, e->angleDelta().y() / 120.0);
    const double anchor = timeForX(e->position().x(), a);
    const double ratio = (anchor - timeStart_) / timeSpan_;
    const double newSpan = std::clamp(
        timeSpan_ * factor, std::max(fullTimeSpan_ / 10000.0, minimumSpan), fullTimeSpan_ * 1000.0);
    timeStart_ = anchor - ratio * newSpan;
    timeSpan_ = newSpan;
    const double yRatio = (a.rect.bottom() - e->position().y()) / a.rect.height();
    const double anchorV = valueCenter_ + (yRatio - .5) * valueSpan_;
    valueSpan_ = std::clamp(valueSpan_ * factor, std::max(fullValueSpan_ / 10000.0, 1.0),
                            fullValueSpan_ * 1000.0);
    valueCenter_ = anchorV - (yRatio - .5) * valueSpan_;
    const double timeLimit = fullTimeSpan_ * 1000.0;
    timeStart_ = std::clamp(timeStart_, fullTimeStart_ - timeLimit,
                            fullTimeStart_ + fullTimeSpan_ + timeLimit - timeSpan_);
    const double valueLimit = fullValueSpan_ * 1000.0;
    valueCenter_ =
        std::clamp(valueCenter_, fullValueCenter_ - valueLimit, fullValueCenter_ + valueLimit);
    update();
    e->accept();
}
void WaveformWidget::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_F)
    {
        fit();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_C)
    {
        setCursorsVisible(!cursorsVisible_);
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right)
    {
        const int which = (e->modifiers() & Qt::ShiftModifier) ? 1 : 0;
        const double direction = e->key() == Qt::Key_Right ? 1.0 : -1.0;
        moveCursor(which, cursorTimes_[which] + direction * timeSpan_ * .01);
        e->accept();
        return;
    }
    QWidget::keyPressEvent(e);
}
void WaveformWidget::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    update();
}
void WaveformWidget::moveCursor(int cursor, double time)
{
    const double lo = fullTimeStart_, hi = fullTimeStart_ + fullTimeSpan_;
    cursorTimes_[cursor] = std::clamp(time, lo, hi);
    updateCursorDelta();
    update();
}
void WaveformWidget::updateCursorDelta()
{
    if (!cursorsVisible_)
    {
        emit cursorDeltaChanged(QStringLiteral("Enable cursors to measure Δt and ΔV"));
        return;
    }
    QString valueA = QStringLiteral("—"), valueB = QStringLiteral("—"), delta = QStringLiteral("—");
    if (capture_ && !capture_->raw.empty())
    {
        const auto a = capture_->raw[nearestSample(*capture_, cursorTimes_[0])];
        const auto b = capture_->raw[nearestSample(*capture_, cursorTimes_[1])];
        const auto ua = sampleMicrovolts(capture_->metadata, a),
                   ub = sampleMicrovolts(capture_->metadata, b);
        valueA = ua ? voltageLabel(static_cast<double>(*ua)) : QStringLiteral("%1 ADC").arg(a);
        valueB = ub ? voltageLabel(static_cast<double>(*ub)) : QStringLiteral("%1 ADC").arg(b);
        if (ua && ub)
            delta = deltaVoltageLabel(static_cast<double>(*ub - *ua));
        else
            delta =
                QStringLiteral("%1 ADC codes")
                    .arg(static_cast<int>(b) - static_cast<int>(a));
    }
    emit cursorDeltaChanged(QStringLiteral("Δt %1 · ΔV %2\nA %3 · B %4")
                                .arg(timeLabel(std::abs(cursorTimes_[1] - cursorTimes_[0])))
                                .arg(delta)
                                .arg(valueA)
                                .arg(valueB));
}

} // namespace dso
