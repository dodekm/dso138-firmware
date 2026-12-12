#include "window.hpp"
#include "studio_style.hpp"
#include "spectrum_view.hpp"
#include "trigger_controls.hpp"
#include "waveform.hpp"

#include <QAbstractItemView>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMenuBar>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStatusBar>
#include <QStyle>
#include <QTabBar>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

namespace dso
{
namespace
{
using studio::Symbol;
using studio::icon;

QFrame *separator()
{
    auto *line = new QFrame;
    line->setObjectName(QStringLiteral("rule"));
    line->setFixedSize(1, 21);
    return line;
}

QLabel *heading(const QString &text)
{
    auto *label = new QLabel(text);
    label->setObjectName(QStringLiteral("section"));
    return label;
}

// Keep long ADC and SI readouts within their column on compact windows.
class Reading final : public QLabel
{
  public:
    Reading() : QLabel(QStringLiteral("—"))
    {
        setObjectName(QStringLiteral("reading"));
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setFixedHeight(29);
    }

  protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        QFont digits = font();
        digits.setPixelSize(std::clamp(width() / 7, 16, 23));
        while (digits.pixelSize() > 10 && QFontMetrics(digits).horizontalAdvance(text()) > width())
            digits.setPixelSize(digits.pixelSize() - 1);
        painter.setFont(digits);
        painter.setPen(palette().windowText().color());
        painter.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter, text());
    }
};

QFrame *card(QWidget *parent = nullptr)
{
    auto *f = new QFrame(parent);
    f->setObjectName(QStringLiteral("card"));
    f->setFrameShape(QFrame::NoFrame);
    return f;
}
QLabel *caption(const QString &text, QWidget *parent = nullptr)
{
    auto *l = new QLabel(text, parent);
    l->setObjectName(QStringLiteral("caption"));
    return l;
}
QLabel *valueLabel(const QString &text, QWidget *parent = nullptr)
{
    auto *l = new QLabel(text, parent);
    l->setObjectName(QStringLiteral("measureValue"));
    return l;
}
} // namespace

void MainWindow::buildUi()
{
    applyStudioStyle();
    auto *menus = new QMenuBar;
    QAction *cursors = buildMenus(menus);
    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("workspace"));
    setCentralWidget(central);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    buildAcquisitionControls(root, menus);
    buildAnalysisPanels(root, cursors);
    buildStatusBar();
}

QAction *MainWindow::buildMenus(QMenuBar *menus)
{
    auto *file = menus->addMenu(QStringLiteral("&File"));
    openAction_ = file->addAction(QStringLiteral("&Open capture…"));
    openAction_->setShortcut(QKeySequence::Open);
    connect(openAction_, &QAction::triggered, this, &MainWindow::chooseOpen);
    saveAction_ = file->addAction(QStringLiteral("&Save capture…"));
    saveAction_->setShortcut(QKeySequence::Save);
    connect(saveAction_, &QAction::triggered, this, [this] { saveSelected(false); });
    exportAction_ = file->addAction(QStringLiteral("Export &CSV…"));
    exportAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+E")));
    connect(exportAction_, &QAction::triggered, this, [this] { saveSelected(true); });
    file->addSeparator();
    demoAction_ = file->addAction(QStringLiteral("Load &demo waveform"));
    demoAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+D")));
    connect(demoAction_, &QAction::triggered, this, &MainWindow::showDemo);
    file->addSeparator();
    auto *exitAction = file->addAction(QStringLiteral("E&xit"));
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);
    auto *view = menus->addMenu(QStringLiteral("&View"));
    fitAction_ = view->addAction(QStringLiteral("Fit waveform"));
    fitAction_->setShortcut(QKeySequence(QStringLiteral("F")));
    connect(fitAction_, &QAction::triggered, this, [this] {
        if (plot_)
            plot_->fit();
    });
    auto *cursors = view->addAction(QStringLiteral("Show cursors"));
    cursors->setCheckable(true);
    freezeAction_ = view->addAction(QStringLiteral("Freeze live display"));
    freezeAction_->setCheckable(true);
    freezeAction_->setEnabled(false);
    connect(freezeAction_, &QAction::toggled, this, [this](bool frozen) {
        freezeDisplay_ = frozen;
        if (!frozen && session_.liveCaptureActive() && !history_.empty())
        {
            const QSignalBlocker blocker(records_);
            records_->setCurrentIndex(0);
            showRecord(0);
        }
        report(frozen ? QStringLiteral("Display frozen · successive live records continue in history")
                      : QStringLiteral("Display follows the newest live capture"));
        updateControls();
    });
    return cursors;
}

void MainWindow::buildAcquisitionControls(QVBoxLayout *root, QMenuBar *menus)
{
    auto *top = new QFrame;
    top->setObjectName(QStringLiteral("header"));
    auto *topLayout = new QHBoxLayout(top);
    topLayout->setContentsMargins(12, 8, 12, 8);
    topLayout->setSpacing(8);
    auto *mark = new QLabel;
    mark->setPixmap(icon(Symbol::Scope).pixmap(28));
    topLayout->addWidget(mark);
    auto *brand = new QLabel(QStringLiteral("DSO138 Studio"));
    brand->setObjectName(QStringLiteral("brand"));
    topLayout->addWidget(brand);
    topLayout->addSpacing(12);
    topLayout->addWidget(separator());
    topLayout->addWidget(menus);
    topLayout->addStretch();
    linkState_ = new QLabel(QStringLiteral("OFFLINE"));
    linkState_->setObjectName(QStringLiteral("statusBadge"));
    topLayout->addWidget(linkState_);
    ports_ = new QComboBox;
    ports_->setObjectName(QStringLiteral("portSelector"));
    ports_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    ports_->setMinimumContentsLength(16);
    ports_->setMaximumWidth(260);
    ports_->setToolTip(QStringLiteral("Select the scope serial port"));
    topLayout->addWidget(ports_);
    auto *refresh = new QPushButton(icon(Symbol::Refresh), QString());
    refresh->setObjectName(QStringLiteral("refreshPorts"));
    refresh->setToolTip(QStringLiteral("Refresh serial ports"));
    refresh->setAccessibleName(QStringLiteral("Refresh ports"));
    refresh->setFixedWidth(34);
    topLayout->addWidget(refresh);
    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshPorts);
    connect(ports_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { updateControls(); });
    connect_ = new QPushButton(QStringLiteral("Connect"));
    connect_->setObjectName(QStringLiteral("connectButton"));
    connect_->setProperty("accent", "primary");
    topLayout->addWidget(connect_);
    connect(connect_, &QPushButton::clicked, this, &MainWindow::toggleConnection);
    root->addWidget(top);
    auto *actions = new QFrame;
    actions->setObjectName(QStringLiteral("transport"));
    auto *actionLayout = new QHBoxLayout(actions);
    actionLayout->setContentsMargins(12, 8, 12, 8);
    actionLayout->setSpacing(8);
    download_ = new QPushButton(icon(Symbol::Download), QStringLiteral("Download held"));
    download_->setObjectName(QStringLiteral("downloadButton"));
    connect(download_, &QPushButton::clicked, this, [this] {
        replaceOnNextFrame_ = true;
        beginOperation(QStringLiteral("Downloading held capture…"));
        session_.downloadHeld();
    });
    single_ = new QPushButton(icon(Symbol::Single), QStringLiteral("Single"));
    single_->setObjectName(QStringLiteral("singleButton"));
    connect(single_, &QPushButton::clicked, this, [this] {
        replaceOnNextFrame_ = true;
        beginOperation(QStringLiteral("Waiting for single capture…"));
        session_.captureSingle(timeoutSeconds_->value() * 1000);
    });
    series_ = new QPushButton(icon(Symbol::Repeat), QStringLiteral("Repeat…"));
    series_->setObjectName(QStringLiteral("repeatButton"));
    series_->setToolTip(QStringLiteral("Request a bounded series of separate legacy Single captures"));
    connect(series_, &QPushButton::clicked, this, &MainWindow::configureSeries);
    live_ = new QPushButton(icon(Symbol::Play), QStringLiteral("Start live"));
    live_->setObjectName(QStringLiteral("liveButton"));
    live_->setProperty("accent", "primary");
    live_->setToolTip(QStringLiteral("Repeated successive captures using the scope's selected Auto, Normal, or Single trigger mode"));
    connect(live_, &QPushButton::clicked, this, [this] {
        if (session_.liveCaptureActive())
        {
            session_.stopLive();
            return;
        }
        replaceOnNextFrame_ = true;
        session_.startLive(timeoutSeconds_->value() * 1000);
    });
    cancel_ = new QPushButton(icon(Symbol::Cancel), QStringLiteral("Cancel"));
    cancel_->setObjectName(QStringLiteral("cancelButton"));
    cancel_->setProperty("accent", "danger");
    actionLayout->addWidget(live_);
    actionLayout->addWidget(single_);
    actionLayout->addWidget(series_);
    actionLayout->addWidget(download_);
    actionLayout->addWidget(separator());
    actionLayout->addWidget(cancel_);
    connect(cancel_, &QPushButton::clicked, &session_, &Session::cancel);
    progress_ = new QProgressBar;
    progress_->setObjectName(QStringLiteral("captureProgress"));
    progress_->setFixedWidth(100);
    progress_->setRange(0, 1);
    progress_->setValue(0);
    progress_->setFormat(QStringLiteral("Ready"));
    actionLayout->addStretch();
    auto *timeoutLabel = caption(QStringLiteral("Timeout"));
    timeoutSeconds_ = new QSpinBox;
    timeoutSeconds_->setObjectName(QStringLiteral("captureTimeout"));
    timeoutSeconds_->setRange(1, 600);
    timeoutSeconds_->setValue(3);
    timeoutSeconds_->setSuffix(QStringLiteral(" s"));
    timeoutSeconds_->setToolTip(QStringLiteral("Time limit for each Single or repeated capture"));
    timeoutLabel->setBuddy(timeoutSeconds_);
    timeoutSeconds_->setAccessibleName(QStringLiteral("Per-capture timeout"));
    actionLayout->addWidget(timeoutLabel);
    actionLayout->addWidget(timeoutSeconds_);
    root->addWidget(actions);
    QWidget::setTabOrder(connect_, live_);
    QWidget::setTabOrder(live_, single_);
    QWidget::setTabOrder(single_, series_);
    QWidget::setTabOrder(series_, download_);
    QWidget::setTabOrder(download_, cancel_);
}

void MainWindow::buildAnalysisPanels(QVBoxLayout *root, QAction *cursors)
{
    auto *content = new QHBoxLayout;
    content->setSpacing(0);
    root->addLayout(content, 1);
    buildAnalysisViews(content, cursors);

    auto *sidebarTabs = new QTabWidget;
    sidebarTabs->setObjectName(QStringLiteral("sidebarTabs"));
    sidebarTabs->setAccessibleName(QStringLiteral("Instrument and measurements panels"));
    sidebarTabs->setDocumentMode(true);
    sidebarTabs->tabBar()->setDrawBase(false);
    sidebarTabs->setFixedWidth(284);
    content->addWidget(sidebarTabs);
    const auto sidebarPage = [sidebarTabs](const QString &title, const QString &id) {
        auto *scroll = new QScrollArea;
        scroll->setObjectName(id);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *page = new QWidget;
        page->setObjectName(QStringLiteral("rail"));
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        scroll->setWidget(page);
        sidebarTabs->addTab(scroll, title);
        return layout;
    };
    auto *sideLayout = sidebarPage(QStringLiteral("Instrument"), QStringLiteral("instrumentSidebarScroll"));
    auto *measurementLayout = sidebarPage(QStringLiteral("Measurements"), QStringLiteral("measurementSidebarScroll"));
    auto *instrumentCard = buildInstrumentCard();
    sideLayout->addWidget(instrumentCard);
    auto *recordCard = buildCaptureCard();
    sideLayout->addWidget(recordCard);
    auto *measureCard = buildMeasurementCard();
    sideLayout->addStretch();
    measurementLayout->addWidget(measureCard);
    measurementLayout->addStretch();
}

void MainWindow::buildAnalysisViews(QHBoxLayout *content, QAction *cursors)
{
    plot_ = new WaveformWidget;
    plot_->setObjectName(QStringLiteral("waveformPlot"));
    plot_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    spectrum_ = new SpectrumView;
    plots_ = new QTabWidget;
    plots_->setObjectName(QStringLiteral("analysisTabs"));
    plots_->setAccessibleName(QStringLiteral("Capture analysis views"));
    plots_->setDocumentMode(true);
    plots_->tabBar()->setDrawBase(false);
    plots_->addTab(plot_, icon(Symbol::Waveform), QStringLiteral("&Waveform"));
    plots_->addTab(spectrum_, icon(Symbol::Spectrum), QStringLiteral("&Spectrum"));
    auto *tools = new QFrame;
    tools->setObjectName(QStringLiteral("plotTools"));
    auto *toolsLayout = new QHBoxLayout(tools);
    toolsLayout->setContentsMargins(0, 0, 6, 4);
    toolsLayout->setSpacing(2);
    const auto tool = [toolsLayout](QAction *action, Symbol symbol, const QString &title) {
        auto *button = new QToolButton;
        action->setIconText(title);
        action->setIcon(icon(symbol));
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        toolsLayout->addWidget(button);
    };
    tool(fitAction_, Symbol::Fit, QStringLiteral("Fit"));
    tool(cursors, Symbol::Cursors, QStringLiteral("Cursors"));
    tool(freezeAction_, Symbol::Freeze, QStringLiteral("Freeze"));
    plots_->setCornerWidget(tools);

    auto *analysis = new QVBoxLayout;
    analysis->setSpacing(0);
    analysis->addWidget(plots_, 1);
    auto *band = new QFrame;
    band->setObjectName(QStringLiteral("readouts"));
    auto *values = new QHBoxLayout(band);
    values->setContentsMargins(14, 8, 8, 8);
    values->setSpacing(12);
    const auto reading = [values](const QString &title) {
        if (values->count())
            values->addWidget(separator());
        auto *column = new QVBoxLayout;
        column->setSpacing(1);
        column->addWidget(heading(title));
        auto *value = new Reading;
        value->setAccessibleName(title);
        column->addWidget(value);
        values->addLayout(column, 1);
        return value;
    };
    frequencyReadout_ = reading(QStringLiteral("FREQUENCY"));
    peakReadout_ = reading(QStringLiteral("PEAK TO PEAK"));
    rmsReadout_ = reading(QStringLiteral("TOTAL RMS"));
    dutyReadout_ = reading(QStringLiteral("DUTY CYCLE"));
    analysis->addWidget(band);
    content->addLayout(analysis, 1);
    connect(plots_, &QTabWidget::currentChanged, this, [this, cursors] {
        plots_->setProperty("spectral", plots_->currentWidget() == spectrum_);
        plots_->tabBar()->style()->unpolish(plots_->tabBar());
        plots_->tabBar()->style()->polish(plots_->tabBar());
        fitAction_->setEnabled(plots_->currentWidget() == plot_);
        cursors->setEnabled(plots_->currentWidget() == plot_);
        if (plots_->currentWidget() != spectrum_ || !records_)
            return;
        const int selected = records_->currentIndex();
        if (selected >= 0 && static_cast<std::size_t>(selected) < history_.size())
            spectrum_->setCapture(history_[static_cast<std::size_t>(selected)].capture);
    });
    connect(plot_, &WaveformWidget::cursorDeltaChanged, this,
            [this](const QString &text) { analysisLabels_.cursorDelta->setText(text); });
    connect(cursors, &QAction::toggled, plot_, &WaveformWidget::setCursorsVisible);
    connect(plot_, &WaveformWidget::cursorsVisibleChanged, cursors, &QAction::setChecked);
}

QWidget *MainWindow::buildInstrumentCard()
{
    auto *instrumentCard = card();
    auto *ic = new QVBoxLayout(instrumentCard);
    ic->setContentsMargins(12, 10, 12, 10);
    ic->setSpacing(9);
    ic->addWidget(heading(QStringLiteral("SCOPE SETTINGS")));
    instrumentSettings_ = caption(QStringLiteral("Offline · settings not available"));
    instrumentSettings_->setObjectName(QStringLiteral("currentInstrumentSettings"));
    instrumentSettings_->setWordWrap(true);
    ic->addWidget(instrumentSettings_);
    auto *timebaseRow = new QHBoxLayout;
    auto *timebaseLabel = caption(QStringLiteral("Timebase"));
    timebaseLabel->setFixedWidth(90);
    timebaseRow->addWidget(timebaseLabel);
    timebaseControl_ = new QComboBox;
    timebaseControl_->setObjectName(QStringLiteral("instrumentTimebase"));
    timebaseControl_->setAccessibleName(QStringLiteral("Instrument timebase"));
    timebaseControl_->addItem(QStringLiteral("Unavailable"));
    timebaseControl_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    timebaseLabel->setBuddy(timebaseControl_);
    timebaseRow->addWidget(timebaseControl_, 1);
    ic->addLayout(timebaseRow);
    connect(timebaseControl_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index < 0 || instrumentSettingsState_.availability != protocol::SettingsAvailability::Supported)
            return;
        const int acknowledged = instrumentSettingsState_.current.timebaseIndex;
        if (index == acknowledged)
            return;
        {
            const QSignalBlocker blocker(timebaseControl_);
            timebaseControl_->setCurrentIndex(acknowledged);
        }
        session_.setTimebase(index);
    });
    auto *modeRow = new QHBoxLayout;
    auto *modeLabel = caption(QStringLiteral("Trigger mode"));
    modeLabel->setFixedWidth(90);
    modeRow->addWidget(modeLabel);
    triggerModeControl_ = new QComboBox;
    triggerModeControl_->setObjectName(QStringLiteral("instrumentTriggerMode"));
    triggerModeControl_->setAccessibleName(QStringLiteral("Instrument trigger mode"));
    triggerModeControl_->addItem(QStringLiteral("Unavailable"));
    triggerModeControl_->setCurrentIndex(0);
    modeLabel->setBuddy(triggerModeControl_);
    modeRow->addWidget(triggerModeControl_, 1);
    ic->addLayout(modeRow);
    connect(triggerModeControl_, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (index < 0 || instrumentSettingsState_.availability != protocol::SettingsAvailability::Supported)
                    return;
                const int mode = triggerModeControl_->itemData(index).toInt();
                if (mode == instrumentSettingsState_.current.triggerMode)
                    return;
                {
                    const QSignalBlocker blocker(triggerModeControl_);
                    const int acknowledged = triggerModeControl_->findData(instrumentSettingsState_.current.triggerMode);
                    triggerModeControl_->setCurrentIndex(acknowledged);
                }
                session_.setTriggerMode(mode);
            });
    triggerControls_ = new TriggerControls(instrumentCard);
    ic->addWidget(triggerControls_);
    connect(triggerControls_, &TriggerControls::triggerRequested, &session_, &Session::setTrigger);
    connect(triggerControls_, &TriggerControls::holdRequested, &session_, &Session::holdLocalRun);
    auto *guidance = caption(QStringLiteral("Use HOLD to start live acquisition. There are gaps between records."));
    guidance->setObjectName(QStringLiteral("holdGuidance"));
    guidance->setWordWrap(true);
    ic->addWidget(guidance);
    return instrumentCard;
}

QWidget *MainWindow::buildCaptureCard()
{
    auto *recordCard = card();
    auto *rc = new QVBoxLayout(recordCard);
    rc->setContentsMargins(12, 10, 12, 10);
    rc->setSpacing(9);
    rc->addWidget(heading(QStringLiteral("CAPTURE HISTORY")));
    records_ = new QComboBox;
    records_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    records_->view()->installEventFilter(this);
    records_->setObjectName(QStringLiteral("captureSelector"));
    rc->addWidget(records_);
    connect(records_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (session_.liveCaptureActive() || !pendingHistory_.empty())
        {
            freezeDisplay_ = index > 0;
            const QSignalBlocker blocker(freezeAction_);
            freezeAction_->setChecked(freezeDisplay_);
        }
        showRecord(index);
    });
    source_ = caption(QStringLiteral("No capture selected"));
    source_->setObjectName(QStringLiteral("captureSource"));
    source_->setTextFormat(Qt::PlainText);
    source_->setWordWrap(true);
    rc->addWidget(source_);
    auto *details = new QHBoxLayout;
    auto *keys = new QLabel(QStringLiteral(
        "Sample rate\nEpoch\nTrigger\nTimebase\nLevel\nTrigger sample\nPre-trigger\nHost interval"));
    keys->setObjectName(QStringLiteral("captureFields"));
    details->addWidget(keys);
    recordInfo_ = new QLabel;
    recordInfo_->setObjectName(QStringLiteral("captureMetadata"));
    recordInfo_->setTextFormat(Qt::PlainText);
    recordInfo_->setAlignment(Qt::AlignRight | Qt::AlignTop);
    recordInfo_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    details->addWidget(recordInfo_, 1);
    rc->addLayout(details);
    return recordCard;
}

QWidget *MainWindow::buildMeasurementCard()
{
    auto *measureCard = card();
    auto *mc = new QVBoxLayout(measureCard);
    mc->setContentsMargins(12, 10, 12, 10);
    mc->setSpacing(5);
    mc->addWidget(heading(QStringLiteral("CAPTURE MEASUREMENTS")));
    analysisLabels_.calibration = caption(QStringLiteral("—"));
    analysisLabels_.calibration->setAccessibleName(QStringLiteral("Capture calibration"));
    analysisLabels_.calibration->setWordWrap(true);
    mc->addWidget(analysisLabels_.calibration);
    auto addMetric = [&](const QString &label, const QString &initial, QLabel *&out,
                         const QString &id) {
        auto *row = new QHBoxLayout;
        row->addWidget(caption(label));
        row->addStretch();
        out = valueLabel(initial);
        out->setObjectName(id);
        out->setAccessibleName(label);
        out->setProperty("metricValue", true);
        row->addWidget(out);
        mc->addLayout(row);
    };
    addMetric(QStringLiteral("Peak to peak"), QStringLiteral("—"),
              analysisLabels_.peakToPeak,
              QStringLiteral("measureVpp"));
    addMetric(QStringLiteral("Minimum"), QStringLiteral("—"),
              analysisLabels_.minimum, QStringLiteral("measureMinimum"));
    addMetric(QStringLiteral("Maximum"), QStringLiteral("—"),
              analysisLabels_.maximum, QStringLiteral("measureMaximum"));
    addMetric(QStringLiteral("Mean"), QStringLiteral("—"),
              analysisLabels_.mean, QStringLiteral("measureMean"));
    addMetric(QStringLiteral("Total RMS"), QStringLiteral("—"),
              analysisLabels_.rms, QStringLiteral("measureRms"));
    addMetric(QStringLiteral("AC RMS"), QStringLiteral("—"),
              analysisLabels_.acRms, QStringLiteral("measureAcRms"));
    addMetric(QStringLiteral("Frequency"), QStringLiteral("—"),
              analysisLabels_.frequency,
              QStringLiteral("measureFrequency"));
    addMetric(QStringLiteral("Period"), QStringLiteral("—"),
              analysisLabels_.period, QStringLiteral("measurePeriod"));
    addMetric(QStringLiteral("Duty cycle"), QStringLiteral("—"),
              analysisLabels_.duty, QStringLiteral("measureDuty"));
    analysisLabels_.quality = caption(QString());
    analysisLabels_.quality->setObjectName(QStringLiteral("measurementQuality"));
    analysisLabels_.quality->setWordWrap(true);
    mc->addWidget(analysisLabels_.quality);
    auto *crow = new QVBoxLayout;
    crow->setSpacing(3);
    crow->addWidget(caption(QStringLiteral("CURSORS  A ↔ B")));
    auto *cursorHelp = caption(QStringLiteral("Drag A/B or use arrows. Shift selects B."));
    cursorHelp->setWordWrap(true);
    crow->addWidget(cursorHelp);
    analysisLabels_.cursorDelta = caption(
        QStringLiteral("Enable cursors to measure Δt and ΔV"));
    analysisLabels_.cursorDelta->setObjectName(QStringLiteral("cursorDelta"));
    analysisLabels_.cursorDelta->setWordWrap(true);
    analysisLabels_.cursorDelta->setMinimumHeight(36);
    crow->addWidget(analysisLabels_.cursorDelta);
    mc->addLayout(crow);
    return measureCard;
}

void MainWindow::buildStatusBar()
{
    status_ = new QLabel(QStringLiteral("Ready"));
    status_->setTextFormat(Qt::PlainText);
    status_->setObjectName(QStringLiteral("statusMessage"));
    status_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    statusBar()->addWidget(status_, 1);
    liveTiming_ = new QLabel;
    liveTiming_->setObjectName(QStringLiteral("liveTiming"));
    liveTiming_->setToolTip(QStringLiteral(
        "Host record delivery rate and interval. The epoch step identifies device sequence changes; "
        "it does not count dropped USB records or missing ADC samples."));
    statusBar()->addPermanentWidget(liveTiming_);
    liveTiming_->hide();
    statusBar()->addPermanentWidget(progress_);
    progress_->setFixedHeight(18);
}

void MainWindow::configureSeries()
{
    QDialog d(this);
    d.setWindowTitle(QStringLiteral("Repeat independent Single captures"));
    d.setStyleSheet(styleSheet());
    auto *form = new QFormLayout(&d);
    auto *note = caption(QStringLiteral(
        "Legacy-compatible mode: each item is a separate Single capture with acquisition and transfer gaps."));
    note->setWordWrap(true);
    form->addRow(note);
    auto *count = new QSpinBox(&d);
    count->setRange(1, 100);
    count->setValue(10);
    count->setObjectName(QStringLiteral("repeatCount"));
    auto *interval = new QSpinBox(&d);
    interval->setRange(0, 60000);
    interval->setSingleStep(100);
    interval->setValue(500);
    interval->setSuffix(QStringLiteral(" ms"));
    interval->setObjectName(QStringLiteral("repeatInterval"));
    form->addRow(QStringLiteral("Number of captures"), count);
    form->addRow(QStringLiteral("Interval"), interval);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted)
        return;
    replaceOnNextFrame_ = false;
    beginOperation(QStringLiteral("Starting repeated Single captures…"));
    session_.captureRepeated(count->value(), timeoutSeconds_->value() * 1000, interval->value());
}

} // namespace dso
