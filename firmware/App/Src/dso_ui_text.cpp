#include "dso_ui_controller.hpp"
#include "dso_acquisition.hpp"
#include "dso_physical_settings.hpp"
#include "dso_scope_screen.hpp"
#include "dso_u64_division.hpp"

#include <cstddef>
#include <cstring>

// Bounded screen-text composition from controller-owned state.
namespace dso {
namespace {
template<std::size_t PoolSize, std::size_t Count, std::size_t OracleCount>
constexpr bool label_pool_matches(const char (&pool)[PoolSize], const std::uint8_t (&offsets)[Count],
                                  const char* const (&oracle)[OracleCount]) noexcept
{
    if (Count != OracleCount || PoolSize >= 256U) { return false; }
    for (std::size_t label{}; label < Count; ++label) {
        if (offsets[label] >= PoolSize) { return false; }
        std::size_t byte{};
        do {
            if (byte >= PoolSize - offsets[label]) { return false; }
            if (pool[offsets[label] + byte] != oracle[label][byte]) { return false; }
        } while (oracle[label][byte++] != '\0');
    }
    return true;
}
template<std::size_t PoolSize, std::size_t Count>
constexpr const char* compact_label(const char (&pool)[PoolSize], const std::uint8_t (&offsets)[Count],
                                    std::size_t index, std::size_t invalid) noexcept
{
    return pool + offsets[index < Count ? index : invalid];
}
constexpr bool label_equals(const char* actual, const char* expected) noexcept
{
    for (std::size_t i{};; ++i) {
        if (actual[i] != expected[i]) { return false; }
        if (expected[i] == '\0') { return true; }
    }
}

// Offsets follow each enum's named ordinal order. Compile-time oracles below
// bind both the packed text and the enum values so reordering requires a review.
constexpr char StorageActionPool[] = "SAVE CONFIG\0LOAD CONFIG\0SAVE CAL\0RESTORE CAL";
constexpr std::uint8_t StorageActionOffsets[]{0U, 12U, 24U, 33U};
constexpr const char* StorageActionOracle[]{"SAVE CONFIG", "LOAD CONFIG", "SAVE CAL", "RESTORE CAL"};
static_assert(label_pool_matches(StorageActionPool, StorageActionOffsets, StorageActionOracle), "Storage action labels/offsets changed");
static_assert(static_cast<std::size_t>(StorageAction::SaveSettings) == 0U &&
              static_cast<std::size_t>(StorageAction::RestoreSettings) == 1U &&
              static_cast<std::size_t>(StorageAction::SaveCalibration) == 2U &&
              static_cast<std::size_t>(StorageAction::RestoreCalibration) == 3U,
              "Update storage action label order");
constexpr char StorageStatusPool[] = "DISABLED\0SAVED\0RESTORED\0EMPTY\0ERROR\0READ ONLY\0HOLD TO SAVE\0READY";
constexpr std::uint8_t StorageStatusOffsets[]{0U, 59U, 59U, 9U, 15U, 24U, 30U, 36U, 46U};
constexpr const char* StorageStatusOracle[]{"DISABLED", "READY", "READY", "SAVED", "RESTORED", "EMPTY", "ERROR", "READ ONLY", "HOLD TO SAVE"};
static_assert(label_pool_matches(StorageStatusPool, StorageStatusOffsets, StorageStatusOracle), "Storage status labels/offsets changed");
static_assert(static_cast<std::size_t>(UiStorageStatus::Disabled) == 0U &&
              static_cast<std::size_t>(UiStorageStatus::Idle) == 1U &&
              static_cast<std::size_t>(UiStorageStatus::Busy) == 2U &&
              static_cast<std::size_t>(UiStorageStatus::Saved) == 3U &&
              static_cast<std::size_t>(UiStorageStatus::Restored) == 4U &&
              static_cast<std::size_t>(UiStorageStatus::Empty) == 5U &&
              static_cast<std::size_t>(UiStorageStatus::Error) == 6U &&
              static_cast<std::size_t>(UiStorageStatus::ReadOnly) == 7U &&
              static_cast<std::size_t>(UiStorageStatus::HoldRequired) == 8U,
              "Update storage status label order");
constexpr char FrequencyStatePool[] = "OK\0LOW\0CYCLES\0FAST\0UNSTABLE\0CLIP\0GND\0RES";
constexpr std::uint8_t FrequencyStateOffsets[]{0U, 3U, 7U, 14U, 19U, 28U, 33U, 37U};
constexpr const char* FrequencyStateOracle[]{"OK", "LOW", "CYCLES", "FAST", "UNSTABLE", "CLIP", "GND", "RES"};
static_assert(label_pool_matches(FrequencyStatePool, FrequencyStateOffsets, FrequencyStateOracle), "Frequency labels/offsets changed");
static_assert(static_cast<std::size_t>(FrequencyStatus::Valid) == 0U &&
              static_cast<std::size_t>(FrequencyStatus::LowAmplitude) == 1U &&
              static_cast<std::size_t>(FrequencyStatus::InsufficientCycles) == 2U &&
              static_cast<std::size_t>(FrequencyStatus::TooFast) == 3U &&
              static_cast<std::size_t>(FrequencyStatus::Unstable) == 4U &&
              static_cast<std::size_t>(FrequencyStatus::Clipped) == 5U &&
              static_cast<std::size_t>(FrequencyStatus::Grounded) == 6U &&
              static_cast<std::size_t>(FrequencyStatus::BelowResolution) == 7U,
              "Update frequency label order");
constexpr char CalibrationStagePool[] = "POINT 1\0POINT 2\0CHECK 3\0VERIFIED\0INSTALLED\0ABORTED\0FAILED\0IDLE";
constexpr std::uint8_t CalibrationStageOffsets[]{58U, 0U, 8U, 16U, 24U, 33U, 43U, 51U};
constexpr const char* CalibrationStageOracle[]{"IDLE", "POINT 1", "POINT 2", "CHECK 3", "VERIFIED", "INSTALLED", "ABORTED", "FAILED"};
static_assert(label_pool_matches(CalibrationStagePool, CalibrationStageOffsets, CalibrationStageOracle), "Calibration stage labels/offsets changed");
static_assert(static_cast<std::size_t>(CalibrationSessionState::Idle) == 0U &&
              static_cast<std::size_t>(CalibrationSessionState::FirstReference) == 1U &&
              static_cast<std::size_t>(CalibrationSessionState::SecondReference) == 2U &&
              static_cast<std::size_t>(CalibrationSessionState::ValidationReference) == 3U &&
              static_cast<std::size_t>(CalibrationSessionState::Verified) == 4U &&
              static_cast<std::size_t>(CalibrationSessionState::Installed) == 5U &&
              static_cast<std::size_t>(CalibrationSessionState::Aborted) == 6U &&
              static_cast<std::size_t>(CalibrationSessionState::Failed) == 7U,
              "Update calibration stage label order");
constexpr char CalibrationFailurePool[] = "Need new reference\0Refs too close\0Bad slope\0Cal out of range\0Rounding failed\0Check 3 failed; BEGIN\0Check DC/session/refs";
constexpr std::uint8_t CalibrationFailureOffsets[]{0U, 19U, 34U, 44U, 61U, 77U, 99U};
constexpr const char* CalibrationFailureOracle[]{"Need new reference", "Refs too close", "Bad slope", "Cal out of range", "Rounding failed", "Check 3 failed; BEGIN", "Check DC/session/refs"};
static_assert(label_pool_matches(CalibrationFailurePool, CalibrationFailureOffsets, CalibrationFailureOracle), "Calibration failure labels/offsets changed");
static_assert(static_cast<std::size_t>(CalibrationStatus::StaleEpoch) == 5U &&
              static_cast<std::size_t>(CalibrationStatus::InsufficientSpan) == 6U &&
              static_cast<std::size_t>(CalibrationStatus::InvalidSlope) == 7U &&
              static_cast<std::size_t>(CalibrationStatus::Unrepresentable) == 8U &&
              static_cast<std::size_t>(CalibrationStatus::FitResidual) == 9U &&
              static_cast<std::size_t>(CalibrationStatus::ValidationFailed) == 10U,
              "Update calibration failure label range");
static_assert(label_equals(compact_label(StorageActionPool, StorageActionOffsets, 99U, 3U), "RESTORE CAL"), "Invalid storage action fallback changed");
static_assert(label_equals(StorageStatusPool + StorageStatusOffsets[1U], "READY"), "Invalid storage status fallback changed");
static_assert(label_equals(compact_label(FrequencyStatePool, FrequencyStateOffsets, 99U, 7U), "RES"), "Invalid frequency fallback changed");
static_assert(label_equals(compact_label(CalibrationStagePool, CalibrationStageOffsets, 99U, 0U), "IDLE"), "Invalid calibration stage fallback changed");
static_assert(label_equals(compact_label(CalibrationFailurePool, CalibrationFailureOffsets, 6U, 6U), "Check DC/session/refs"), "Calibration failure fallback changed");

// Small bounded formatter: no printf floating point, locale, heap, or hidden
// std::string storage. SI case remains significant throughout the screen.
class ScreenTextBuilder final {
public:
    ScreenTextBuilder(char* buffer, std::uint16_t size, ScreenTextRange& range) noexcept
        : data_{buffer}, range_{range}, size_{size}
    {
    }

    // Scope exit terminates the label, clears its old suffix, and publishes the dirty range.
    // Share this code across all scene labels.
#if defined(__GNUC__)
    __attribute__((noinline))
#endif
    ~ScreenTextBuilder() noexcept
    {
        if (data_[used_] != '\0') {
            auto tail = used_;
            while (tail + 1U < size_ && data_[tail] != '\0') {
                // A short LCD span can start after the first terminator.
                data_[tail++] = '\0';
            }
            range_.include(used_, tail); // Erase every previously visible suffix glyph.
        }
        data_[used_] = '\0';
    }

    ScreenTextBuilder(const ScreenTextBuilder&) = delete;
    ScreenTextBuilder& operator=(const ScreenTextBuilder&) = delete;

    ScreenTextBuilder& add(const char* value) noexcept
    {
        // Compare the previous label in place before overwriting each byte.
        // Terminate once, after composition: intermediate add() calls must not
        // erase old bytes before the exact comparison reaches them.
        while (*value != '\0' && used_ + 1U < size_) {
            if (data_[used_] != *value) {
                range_.include(used_, static_cast<std::uint16_t>(used_ + 1U));
            }
            data_[used_++] = *value++;
        }
        return *this;
    }

    // All formatter integer parts fit uint32_t: calibration input is bounded to +/-100 V,
    // ADC-derived quantities cover at most 4095 codes, and decimal callers format
    // bounded timer/sample/frequency ratios. Ten digits therefore cover every UI value.
    ScreenTextBuilder& number(std::uint32_t value) noexcept
    {
        char digits[11];
        auto* digit = digits + sizeof(digits) - 1U;
        *digit = '\0';
        do {
            *--digit = static_cast<char>('0' + value % 10U);
            value /= 10U;
        } while (value != 0U);
        return add(digit);
    }

    ScreenTextBuilder& signed_number(std::int32_t value) noexcept
    {
        const auto bits = static_cast<std::uint32_t>(value);
        if (value < 0) {
            add("-");
        }
        return number(value < 0 ? 0U - bits : bits);
    }

    ScreenTextBuilder& decimal(std::uint64_t numerator, std::uint64_t denominator) noexcept
    {
        const auto scaled = detail::divide_u64(numerator * 100U + denominator / 2U,
                                               denominator)
                                .quotient;
        const auto integer = detail::divide_u64(scaled, 100U);
        number(static_cast<std::uint32_t>(integer.quotient));
        const auto fraction = static_cast<std::uint32_t>(integer.remainder);
        if (fraction != 0U) {
            add(".");
            const char digits[]{static_cast<char>('0' + fraction / 10U),
                                static_cast<char>('0' + fraction % 10U), '\0'};
            add(digits);
        }
        return *this;
    }

private:
    char* data_;
    ScreenTextRange& range_;
    std::uint16_t size_;
    std::uint16_t used_{};
};

struct LabelLayout {
    std::uint16_t offset;
    std::uint8_t capacity;
};

// Same order as ScreenTextField. The axis marker is managed by the renderer.
constexpr LabelLayout Labels[]{
    {offsetof(ScreenSnapshot, status), sizeof(ScreenSnapshot::status)},
    {offsetof(ScreenSnapshot, quality), sizeof(ScreenSnapshot::quality)},
    {offsetof(ScreenSnapshot, channel), sizeof(ScreenSnapshot::channel)},
    {offsetof(ScreenSnapshot, timebase), sizeof(ScreenSnapshot::timebase)},
    {offsetof(ScreenSnapshot, trigger), sizeof(ScreenSnapshot::trigger)},
    {offsetof(ScreenSnapshot, sampling), sizeof(ScreenSnapshot::sampling)},
    {offsetof(ScreenSnapshot, record), sizeof(ScreenSnapshot::record)},
    {offsetof(ScreenSnapshot, focus), sizeof(ScreenSnapshot::focus)},
    {offsetof(ScreenSnapshot, hint), sizeof(ScreenSnapshot::hint)},
    {offsetof(ScreenSnapshot, notice), sizeof(ScreenSnapshot::notice)}
};
static_assert(sizeof(Labels) == ScreenTextFieldCount * sizeof(LabelLayout));
static_assert([] {
    for (const auto label : Labels) {
        if (label.capacity > 64U) { return false; }
    }
    return true;
}(), "Text capacity exceeds the dirty-range glyph limit");

struct SceneLabels {
    ScreenSnapshot& scene;
    ScreenTextRange* ranges;

#if defined(__GNUC__)
    __attribute__((noinline))
#endif
    [[nodiscard]] ScreenTextBuilder edit(ScreenTextField field) const noexcept
    {
        const auto index = screen_text_index(field);
        const auto layout = Labels[index];
        auto* const label = reinterpret_cast<char*>(&scene) + layout.offset;
        return ScreenTextBuilder{label, layout.capacity, ranges[index]};
    }

#if defined(__GNUC__)
    __attribute__((noinline))
#endif
    void set(ScreenTextField field, const char* value) const noexcept { edit(field).add(value); }
};

void voltage(ScreenTextBuilder& text, std::int64_t microvolts) noexcept
{
    const auto magnitude = microvolts < 0 ? static_cast<std::uint64_t>(-(microvolts + 1)) + 1U : static_cast<std::uint64_t>(microvolts);
    if (microvolts < 0) { text.add("-"); }
    if (magnitude >= 1000000U) { text.decimal(magnitude, 1000000U).add("V"); }
    else if (magnitude >= 1000U) { text.decimal(magnitude, 1000U).add("mV"); }
    else { text.number(static_cast<std::uint32_t>(magnitude)).add("uV"); }
}
void timebase(ScreenTextBuilder& text, std::uint32_t microseconds) noexcept
{
    if (microseconds >= 1000000U) { text.decimal(microseconds, 1000000U).add("s/div"); }
    else if (microseconds >= 1000U) { text.decimal(microseconds, 1000U).add("ms/div"); }
    else { text.number(microseconds).add("us/div"); }
}
const char* mode_name(TriggerMode mode) noexcept
{
    return mode == TriggerMode::Auto ? "AUTO" : mode == TriggerMode::Normal ? "NORMAL" : "SINGLE";
}
void trigger_label(ScreenTextBuilder& label, TriggerMode mode, TriggerEdge edge, std::uint16_t level) noexcept
{
    label.add(mode_name(mode)).add(edge == TriggerEdge::Rising ? "  \x12 ADC " : "  \x13 ADC ").number(level);
}
const char* coupling_name(InputCoupling coupling) noexcept
{
    return coupling == InputCoupling::Dc ? "DC" : coupling == InputCoupling::Ac ? "AC" :
        coupling == InputCoupling::Ground ? "GND" : "?";
}
const char* storage_action_name(StorageAction action) noexcept
{
    return compact_label(StorageActionPool, StorageActionOffsets, static_cast<std::size_t>(action), 3U);
}
const char* storage_status_name(UiStorageStatus status) noexcept
{
    const auto index = static_cast<std::size_t>(status);
    return StorageStatusPool + StorageStatusOffsets[index < sizeof(StorageStatusOffsets) ? index : 1U];
}
const char* calibration_action_name(CalibrationAction action) noexcept
{
    switch (action) {
    case CalibrationAction::Begin: return "BEGIN";
    case CalibrationAction::AcceptReference: return "ACCEPT REF";
    case CalibrationAction::Install: return "INSTALL";
    default: return "ABORT";
    }
}
const char* measurement_view_name(MeasurementView view) noexcept
{
    switch (view) {
    case MeasurementView::Overview: return "OVERVIEW";
    case MeasurementView::Amplitude: return "AMPLITUDE";
    case MeasurementView::Rms: return "RMS/MEAN";
    default: return "FREQ";
    }
}
const char* frequency_state(FrequencyStatus status) noexcept
{
    return compact_label(FrequencyStatePool, FrequencyStateOffsets, static_cast<std::size_t>(status), 7U);
}
void microhertz(ScreenTextBuilder& text, std::uint64_t value) noexcept;
void frequency(ScreenTextBuilder& text, const MeasurementResult& result) noexcept
{
    if (result.frequency_status != FrequencyStatus::Valid) { text.add("-- ").add(frequency_state(result.frequency_status)); return; }
    microhertz(text, result.frequency_microhertz);
}
void microhertz(ScreenTextBuilder& text, std::uint64_t value) noexcept
{
    if (value >= 1000000000000ULL) { text.decimal(value, 1000000000000ULL).add("MHz"); }
    else if (value >= 1000000U) { text.decimal(value, 1000000U).add("Hz"); }
    else if (value >= 1000U) { text.decimal(value, 1000U).add("mHz"); }
    else { text.number(static_cast<std::uint32_t>(value)).add("uHz"); }
}
const char* calibration_stage(CalibrationSessionState state) noexcept
{
    return compact_label(CalibrationStagePool, CalibrationStageOffsets, static_cast<std::size_t>(state), 0U);
}
const char* calibration_failure(CalibrationStatus status_value) noexcept
{
    const auto status = static_cast<std::size_t>(status_value);
    const auto index = status >= 5U && status <= 10U ? status - 5U : 6U;
    return compact_label(CalibrationFailurePool, CalibrationFailureOffsets, index, 6U);
}
const char* calibration_failure(const CalibrationSession& session) noexcept
{
    return calibration_failure(session.fit_status());
}
}

// Keep measurement pages out of the larger scene formatter's live range.
#if defined(__GNUC__)
__attribute__((noinline))
#endif
void ScopeController::format_measurements(ScreenTextField destination) noexcept
{
    const SceneLabels labels{screen_.view_, screen_.text_ranges_.data()};
    auto text = labels.edit(destination);
    const auto* result = measurements();
    if (result == nullptr) { text.add("No data"); return; }
    if (result->adc_clipped) {
        text.add("ADC CLIP   ").number(result->rail_low_samples + result->rail_high_samples);
        text.add(" rail hits");
        return;
    }
    const auto page = ui_.settings().measurement_view;
    if (page == MeasurementView::Frequency) {
        text.add("F "); frequency(text, *result);
        text.add("  N ").number(result->periods);
        if (result->periods != 0U) {
            text.add("  P ").decimal(result->minimum_period_q16, 65536U).add("..");
            text.decimal(result->maximum_period_q16, 65536U).add(" smp");
        }
        return;
    }
    if (page == MeasurementView::Amplitude) {
        if (result->voltage_available) {
            text.add("Vpp "); voltage(text, static_cast<std::int64_t>(result->peak_to_peak_microvolts));
        } else {
            text.add("PP ").number(result->peak_to_peak_codes).add("c");
        }
        return;
    }
    if (page == MeasurementView::Rms) {
        if (result->voltage_available) {
            text.add("RMS "); voltage(text, static_cast<std::int64_t>(result->rms_microvolts));
            text.add(" MEAN "); voltage(text, result->mean_microvolts);
        } else {
            text.add("ADC RMS ").decimal(result->rms_code_q16, 65536U).add("c AVG ")
                .decimal(result->mean_code_q16, 65536U).add("c PP ").number(result->peak_to_peak_codes).add("c");
        }
        return;
    }
    text.add("F "); frequency(text, *result);
    if (result->voltage_available) {
        text.add("   RMS "); voltage(text, static_cast<std::int64_t>(result->rms_microvolts));
        text.add("   Vpp "); voltage(text, static_cast<std::int64_t>(result->peak_to_peak_microvolts));
    } else {
        text.add(" ADC RMS ").decimal(result->rms_code_q16, 65536U).add("c PP ").number(result->peak_to_peak_codes).add("c");
    }
}

void ScopeController::format_scene() noexcept
{
    const auto& retained = retained_frame_;
    // The renderer owns this composition buffer. Release its active read before
    // changing any field; the attached foreground controller is its sole writer.
    screen_.cancel();
    auto& scene = screen_.view_;
    const SceneLabels labels{scene, screen_.text_ranges_.data()};
    // Compose in place. Avoid a second snapshot on the foreground stack.
    scene.zero_y = -1; scene.trigger_y = -1; scene.trigger_x = -1;
    scene.zero_label[0] = '\0';
    scene.epoch = revision_;
    scene.waveform = retained.valid && analysis_.projection.available ? &analysis_.projection : nullptr;
    const auto& settings = ui_.settings();
    const auto kind = retained.valid ? retained.calibration.kind : CalibrationKind::Unavailable;
    const bool spectrum = ui_.domain() == Domain::Spectrum;
    if (spectrum) {
        const auto* spectrum_result = analysis_.spectrum.result();
        labels.set(ScreenTextField::Quality, "FFT");
        labels.set(ScreenTextField::Channel, "FFT 512 HANN AC");
        labels.set(ScreenTextField::Timebase, "0dBFS=2048 ADC");
        auto peak = labels.edit(ScreenTextField::Trigger);
        if (spectrum_result != nullptr && spectrum_result->available && spectrum_result->peak_available) {
            peak.add("Pk "); microhertz(peak, analysis_.spectrum.peak_frequency_microhertz()); peak.add(" ");
            const auto level = static_cast<std::int32_t>(spectrum_result->peak_dbfs_x100);
            const auto magnitude = static_cast<std::uint32_t>(level < 0 ? -level : level);
            if (level < 0) { peak.add("-"); }
            peak.decimal(magnitude, 100U).add("dBFS");
        } else { peak.add("Peak --"); }
        if (spectrum_result != nullptr && spectrum_result->available) {
            auto sampling = labels.edit(ScreenTextField::Sampling);
            sampling.add("df "); microhertz(sampling, spectrum_result->bin_spacing_microhertz);
            auto span = labels.edit(ScreenTextField::Record);
            span.add("0.. "); microhertz(span, spectrum_result->nyquist_microhertz); span.add(" 10dB/div");
            std::memcpy(scene.zero_label, "0dB", sizeof("0dB"));
            scene.zero_y = static_cast<std::int16_t>(SpectrumPlotTop);
        } else {
            labels.set(ScreenTextField::Sampling, "df --");
            const char* fft_issue;
            if (!retained.valid) { fft_issue = "FFT needs a held record"; }
            else if (retained.metadata.capture.length < SpectrumLength) {
                fft_issue = "FFT needs 512 samples";
            }
            else if (retained.metadata.timing.timer_hz == 0U ||
                     retained.metadata.timing.divider == 0U) {
                fft_issue = "FFT timing unknown";
            }
            else { fft_issue = "FFT unavailable"; }
            labels.set(ScreenTextField::Record, fft_issue);
            scene.zero_label[0] = '\0';
        }
    } else {
        labels.set(ScreenTextField::Quality, kind == CalibrationKind::Measured ? "CAL" : kind == CalibrationKind::Nominal ? "NOM" : "RAW");
        const auto& physical = retained.valid ? retained.metadata.physical : ui_.physical();
        auto channel = labels.edit(ScreenTextField::Channel);
        channel.add(coupling_name(physical.coupling)).add(" ");
        if (retained.valid && kind == CalibrationKind::Unavailable) { channel.add("SEN "); }
        if (physical.microvolts_per_div != 0U) { voltage(channel, physical.microvolts_per_div); channel.add("/div"); }
        else { channel.add("Set range"); }
        auto time = labels.edit(ScreenTextField::Timebase);
        timebase(time, scope_timebase_us(settings.timebase_index));
        const auto mode = retained.valid ? retained.metadata.capture.mode : settings.mode;
        const auto edge = retained.valid ? retained.metadata.capture.edge : settings.edge;
        const auto level = retained.valid ? retained.metadata.capture.level : settings.trigger_level_code;
        auto trigger = labels.edit(ScreenTextField::Trigger);
        trigger_label(trigger, mode, edge, level);
        if (retained.valid) {
            trigger.add(retained.metadata.edge_triggered ? " TRIG" : " FREE");
            auto sampling = labels.edit(ScreenTextField::Sampling);
            const auto divider = std::uint64_t{retained.metadata.timing.divider};
            if (divider >= 14062500U) {
                sampling.add("dt ").decimal(divider * 1000U, retained.metadata.timing.timer_hz).add("ms");
            }
            else if (retained.metadata.timing.timer_hz >= divider * 1000U) {
                sampling.decimal(retained.metadata.timing.timer_hz, divider * 1000U).add("kS/s");
            }
            else { sampling.decimal(retained.metadata.timing.timer_hz, divider).add("S/s"); }
            format_measurements(ScreenTextField::Record);
            std::int32_t zero{}, threshold{};
            const auto viewport = view();
            if (kind == CalibrationKind::Unavailable) {
                std::memcpy(scene.zero_label, "REF", sizeof("REF"));
                if (project_code_y(2048U, retained.metadata, retained.calibration, viewport, zero) &&
                    zero >= 0 && zero < ScopePlotHeight) {
                    scene.zero_y = static_cast<std::int16_t>(zero);
                }
            } else {
                std::memcpy(scene.zero_label, "0V", sizeof("0V"));
                zero = ScopePlotHeight / 2 + settings.vertical_offset_pixels;
                if (zero >= 0 && zero < ScopePlotHeight) { scene.zero_y = static_cast<std::int16_t>(zero); }
            }
            if (project_code_y(level, retained.metadata, retained.calibration, viewport, threshold) &&
                threshold >= 0 && threshold < ScopePlotHeight) {
                scene.trigger_y = static_cast<std::int16_t>(threshold);
            }
            std::int64_t trigger_x{};
            if (project_trigger_x(retained.metadata, viewport, trigger_x) &&
                trigger_x >= 0 && trigger_x <= ScopePlotWidth) {
                scene.trigger_x = static_cast<std::int16_t>(trigger_x == ScopePlotWidth ? ScopePlotWidth - 1U : trigger_x);
            }
        } else {
            labels.set(ScreenTextField::Sampling, "NO RECORD");
            labels.set(ScreenTextField::Record, "No trace");
        }
    }
}

namespace {
// The footer and SEL dispatch use the same transition. Only fields reached
// by SEL need a destination label. Setup opens its branches with + or -.
const char* next_field(UiFocus focus) noexcept
{
    switch (next_focus(focus)) {
    case UiFocus::TriggerMode:           return "Trigger";
    case UiFocus::Domain:                return "View";
    case UiFocus::Measurements:          return "Readings";
    case UiFocus::Setup:                 return "Setup";
    case UiFocus::TriggerPosition:       return "Trig pos";
    case UiFocus::VerticalPosition:      return "Vertical";
    case UiFocus::HorizontalPosition:    return "Pan";
    case UiFocus::Calibration:           return "DC cal";
    case UiFocus::CalibrationReference:  return "Ref";
    case UiFocus::CalibrationTolerance:  return "Tolerance";
    case UiFocus::CalibrationCapture:    return "Capture";
    default:                             return "Time";
    }
}
}

// The plot describes a completed record. These four bands describe the
// operator's current choices, even while a trigger is outstanding.
void ScopeController::format_controls() noexcept
{
    const SceneLabels labels{screen_.view_, screen_.text_ranges_.data()};
    const auto& settings = ui_.settings();
    const auto field = ui_.focus();
    const auto& frame = retained_frame_;
    const bool running = ui_.wants_run();
    const bool active = acquisition_running();
    const bool single = settings.mode == TriggerMode::Single;
    const bool remote = active && host_.request != 0U;
    const bool waiting = active && settings.mode != TriggerMode::Auto &&
        acquisition_.capture_.state() == CaptureState::Armed;
    const bool fault = ui_.state() == UiRunState::Fault;
    const auto stage = calibration_session_.state();

    labels.set(ScreenTextField::Status, fault ? "! FAULT" : remote ? "\x1f USB" :
        !running ? "\x11 HOLD" : ui_.state() == UiRunState::ArmPending ? "\x1f START" :
        waiting ? (single ? "\x1f ARMED" : "\x1f NORMAL") :
        !ui_.physical_ready() ? "! SWITCH" : ui_.capture_inhibited() ? "! PAUSED" : "\x10 RUN");

    auto focus = labels.edit(ScreenTextField::Focus);
    switch (field) {
    case UiFocus::Timebase:
        focus.add("\x16 TIME   +/- ").add(ui_.domain() == Domain::Spectrum ? "Next  " : frame.valid && !running ? "Zoom  " : "Scale  ");
        timebase(focus, scope_timebase_us(settings.timebase_index));
        break;
    case UiFocus::TriggerMode:
        focus.add("TRIGGER   + Mode ").add(mode_name(settings.mode))
             .add(settings.edge == TriggerEdge::Rising ? "    - Edge \x12 Rising" : "    - Edge \x13 Falling");
        break;
    case UiFocus::Domain:
        focus.add(ui_.domain() == Domain::Spectrum ? "\x15 SPECTRUM     - Scope" : "\x14 SCOPE     + Spectrum");
        break;
    case UiFocus::Measurements:
        focus.add("READINGS   +/- ").add(measurement_view_name(settings.measurement_view));
        if (settings.measurement_view == MeasurementView::Amplitude && measurements() != nullptr && measurements()->amplitude_valid) {
            focus.add("   Peak "); voltage(focus, static_cast<std::int64_t>(measurements()->peak_microvolts));
        }
        break;
    case UiFocus::Setup: focus.add("SETUP  + Level/position  - Store/DC cal"); break;
    case UiFocus::TriggerLevel: focus.add("\x1b LEVEL  +/- ADC ").number(settings.trigger_level_code); break;
    case UiFocus::TriggerPosition: focus.add("\x1a TRIG POS   +/- ").decimal(settings.trigger_position_permille, 10U).add("%"); break;
    case UiFocus::VerticalPosition: focus.add("\x17 VERTICAL    +/- ").signed_number(settings.vertical_offset_pixels).add(" px"); break;
    case UiFocus::HorizontalPosition: focus.add("\x18 PAN    +/- ").signed_number(settings.horizontal_offset_samples).add(" samples"); break;
    case UiFocus::Storage: focus.add("\x1c STORE   +/- ").add(storage_action_name(ui_.storage_action())); break;
    case UiFocus::CalibrationReference:
    case UiFocus::CalibrationTolerance:
        if (field == UiFocus::CalibrationReference) { focus.add("REF +/- ").signed_number(ui_.reference_microvolts()); }
        else { focus.add("TOL +/- ").number(ui_.tolerance_microvolts()); }
        focus.add("uV    Step ").number(ui_.calibration_edit_step()).add("uV");
        break;
    case UiFocus::Calibration: focus.add("DC CAL   +/- ").add(calibration_action_name(ui_.calibration_action())); break;
    case UiFocus::CalibrationCapture: focus.add("SAMPLE DC    - Edit ref     + Review"); break;
    default: break;
    }

    auto hint = labels.edit(ScreenTextField::Hint);
    if (ui_.confirmation_pending()) {
        const auto* command = field == UiFocus::Storage ? storage_action_name(ui_.storage_action()) : "INSTALL IN RAM";
        labels.edit(ScreenTextField::Notice).add("Confirm ").add(command).add("?");
        hint.add("OK confirm    SEL or +/- cancel");
        return;
    }
    // A local key restores the pre-USB selection before dispatch.
    const bool local_single = host_.override_active ? host_.prior_settings.mode == TriggerMode::Single : single;
    const char* ok = running ? (waiting || remote || single ? "Stop" : "Hold") : local_single ? "Arm" : "Run";
    if (!remote && ui_.tool_selected()) {
        // A completed one-shot enters Hold as soon as this scene commits.
        ok = running || (ui_.state() != UiRunState::Hold && ui_.state() != UiRunState::FrameReady) ? "Hold" :
            field == UiFocus::Calibration || field == UiFocus::Storage ? "Select" : "Step";
    }
    hint.add("SEL \x1e ").add(next_field(field)).add("    Hold SEL \x1d Time    OK ").add(ok);
    if (field == UiFocus::Measurements && ui_.domain() == Domain::Spectrum && !active && frame.valid && !fault &&
        !host_.override_active && ui_.physical_ready()) {
        format_measurements(ScreenTextField::Notice);
        return;
    }
    auto note = labels.edit(ScreenTextField::Notice);
    if (fault) { note.add("Retry   Hold SEL then OK"); }
    else if (remote || host_.override_active) { note.add("USB   Keys use local settings"); }
    else if (!ui_.physical_ready()) { note.add("Check switches"); }
    else if (field == UiFocus::Storage) {
        if (stage == CalibrationSessionState::Installed && storage_.status == UiStorageStatus::Idle) {
            note.add("Installed in RAM   Save to keep");
        } else { note.add("Last result  ").add(storage_status_name(storage_.status)); }
    } else if (field >= UiFocus::Calibration) {
        note.add(calibration_stage(stage)).add("  ");
        if (calibration_status_ == UiCalibrationStatus::Disabled) { note.add("Board ID needed"); }
        else if (calibration_status_ == UiCalibrationStatus::HoldRequired) { note.add("Hold"); }
        else if (calibration_status_ == UiCalibrationStatus::ReferenceRequired) { note.add("Hold fresh DC"); }
        else if (calibration_status_ == UiCalibrationStatus::Error &&
                 calibration_session_.status() == CalibrationSessionStatus::State) { note.add("Rejected"); }
        else if (stage == CalibrationSessionState::Verified || stage == CalibrationSessionState::Installed ||
                 calibration_session_.fit_status() == CalibrationStatus::ValidationFailed) {
            note.add("Err ").number(calibration_session_.validation_error_microvolts()).add("uV  Tol ")
                .number(calibration_session_.validation_tolerance_microvolts()).add("uV");
        } else if (calibration_status_ == UiCalibrationStatus::Error) { note.add(calibration_failure(calibration_session_)); }
        else if (field == UiFocus::CalibrationCapture) {
            note.add(settings.mode == TriggerMode::Auto ? "Run then Hold   + Review" : "Use Auto for DC");
        }
        else { note.add("DC only   Keep range fixed"); }
    } else if (!config_.acquisition_enabled) { note.add("Hardware disabled"); }
    else if (ui_.capture_inhibited()) { note.add("Capture unavailable"); }
    else if (waiting) {
        note.add("Waiting for edge");
        if (frame.valid) { note.add("   Last trace"); }
    } else if (frame.valid && !same_physical_settings(frame.metadata.physical, ui_.physical())) {
        note.add("Old trace   Next ").add(coupling_name(ui_.physical().coupling)).add(" ");
        voltage(note, ui_.physical().microvolts_per_div); note.add("/div");
    } else if (!frame.valid) { note.add("\x19 Check range and coupling"); }
    else if (!active && ui_.domain() == Domain::Scope && !analysis_.projection.visible) {
        note.add("Off screen   Check Pan / Vertical");
    } else if (frame.timebase_index != settings.timebase_index) {
        note.add("Recorded "); timebase(note, scope_timebase_us(frame.timebase_index));
        note.add("   Next "); timebase(note, scope_timebase_us(settings.timebase_index));
    } else if (frame.metadata.capture.mode != settings.mode || frame.metadata.capture.edge != settings.edge ||
               frame.metadata.capture.level != settings.trigger_level_code) {
        trigger_label(note.add("Next "), settings.mode, settings.edge, settings.trigger_level_code);
    } else if (ui_.domain() == Domain::Spectrum) { note.add("View - for Scope"); }
    else if (measurements() != nullptr && measurements()->adc_clipped) { note.add("Clip   Raise V/div"); }
    else if (ui_.physical().coupling == InputCoupling::Ground) { note.add("GND   Try DC or AC"); }
    else if (frame.calibration.kind == CalibrationKind::Unavailable) { note.add("Raw ADC codes"); }
    else if (analysis_.projection.interpolated) { note.add("Interpolated trace"); }
    else if (measurements() != nullptr && measurements()->frequency_status == FrequencyStatus::InsufficientCycles) {
        note.add("Few cycles   Increase time/div");
    } else if (settings.measurement_view == MeasurementView::Frequency) { note.add("Nominal clock   Alias risk"); }
    else if (ui_.physical().coupling == InputCoupling::Ac) { note.add("AC coupled"); }
    else { note.add("Time > Trigger > View > Readings > Setup"); }
}

} // namespace dso
