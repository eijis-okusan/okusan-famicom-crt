#pragma once

#include <cstdint>

/**
 * Pure C++17 domain types shared across the emulator core, DSP audio pipeline,
 * video layout math, and platform frontends without pulling in OS frameworks.
 */

/// Audio output profile matching the selected television / monitor connection.
enum class TvAudioProfile : int {
    DirectMonitor = 0, // Pure APU output (RGB monitor / CZ-612D)
    ShowaRfMono   = 1, // 1980s 14" mono TV speaker + VHF FM hiss & 60 Hz sync buzz
    HeiseiAvTv    = 2  // 1990s CRT TV speaker over clean RCA AV input (fuller range, no FM hiss)
};

/// Canonical mutually-exclusive CRT display mode selected by the user.
enum class CrtDisplayMode : int {
    Rgb15k = 0,      // 15 kHz RGB monitor
    ColorRf,         // 1980s Color VHF RF television
    BwRf,            // 1970s P4 Monochrome VHF RF television
    Cz612d31k,       // Sharp X68000 CZ-612D 31.5 kHz progressive RGB monitor
    HeiseiComposite  // 1990s Heisei Japanese CRT TV via RCA composite video + "ビデオ" OSD
};

/// User-configurable analog television and CRT monitor display options.
/// Underlying boolean fields are preserved for backwards-compatible NSUserDefaults persistence;
/// prefer `displayMode()` / `setDisplayMode()` for state inspection and transitions.
struct CrtDisplayConfig {
    bool rfMode = true;        // false = RGB/Composite/31.5kHz, true = VHF RF Television
    bool monochrome = false;   // true (when rfMode) = 1970s P4 B&W RF television
    bool x68k31kMode = false;  // true (when !rfMode) = Sharp X68000 CZ-612D 31.5 kHz RGB CRT
    bool compositeMode = false;// true (when !rfMode && !x68k31kMode) = Heisei-era RCA Composite TV
    bool interlaced = true;    // true = 480i alternating fields, false = 240p (unused in 31.5 kHz)
    bool hdrEnabled = true;    // true = unlock HDR/EDR headroom + CRT ABL physics
    float hvBloom = 1.0f;      // Flyback high-voltage bloom strength (0.0 .. 2.0)
    float curvature = 1.0f;    // CRT glass barrel curvature (0.0 .. 1.5)
    float slotMask = 1.0f;     // Shadow/slot/dot-trio mask intensity (0.0 .. 1.5)
    float rfSnow = 1.0f;       // RF noise floor (0.0 .. 2.0)
    float rfSignal = 1.0f;     // RF interference / chroma artifact level (0.0 .. 2.0)

    /// Resolves the canonical active display mode from the persisted boolean flags.
    CrtDisplayMode displayMode() const {
        if (rfMode) return monochrome ? CrtDisplayMode::BwRf : CrtDisplayMode::ColorRf;
        if (x68k31kMode) return CrtDisplayMode::Cz612d31k;
        if (compositeMode) return CrtDisplayMode::HeiseiComposite;
        return CrtDisplayMode::Rgb15k;
    }

    /// Atomically selects a display mode, keeping all persisted mode flags mutually consistent.
    void setDisplayMode(CrtDisplayMode mode) {
        rfMode        = (mode == CrtDisplayMode::ColorRf || mode == CrtDisplayMode::BwRf);
        monochrome    = (mode == CrtDisplayMode::BwRf);
        x68k31kMode   = (mode == CrtDisplayMode::Cz612d31k);
        compositeMode = (mode == CrtDisplayMode::HeiseiComposite);
    }

    bool isRgb15k() const          { return displayMode() == CrtDisplayMode::Rgb15k; }
    bool isColorRf() const         { return displayMode() == CrtDisplayMode::ColorRf; }
    bool isBwRf() const            { return displayMode() == CrtDisplayMode::BwRf; }
    bool isCz612d31k() const       { return displayMode() == CrtDisplayMode::Cz612d31k; }
    bool isHeiseiComposite() const { return displayMode() == CrtDisplayMode::HeiseiComposite; }

    /// Returns the audio speaker/input profile associated with the active monitor mode.
    TvAudioProfile audioProfile() const {
        switch (displayMode()) {
            case CrtDisplayMode::ColorRf:
            case CrtDisplayMode::BwRf:            return TvAudioProfile::ShowaRfMono;
            case CrtDisplayMode::HeiseiComposite: return TvAudioProfile::HeiseiAvTv;
            case CrtDisplayMode::Rgb15k:
            case CrtDisplayMode::Cz612d31k:       return TvAudioProfile::DirectMonitor;
        }
        return TvAudioProfile::DirectMonitor;
    }

    bool matchesRgbFlatPreset() const {
        return isRgb15k() && curvature < 0.1f;
    }

    bool matchesRfCurvedNoisePreset() const {
        return isColorRf() && curvature > 0.1f && rfSnow > 0.1f;
    }

    bool matchesHeiseiCompositePreset() const {
        return isHeiseiComposite() && interlaced && curvature > 0.1f && slotMask > 0.1f;
    }

    bool matchesCz612d31kPreset() const {
        return isCz612d31k() && curvature > 0.1f && hvBloom > 0.1f && slotMask > 0.1f;
    }

    /// Returns a flat-screen 15 kHz RGB monitor preset while preserving interlace/HDR preferences.
    static CrtDisplayConfig rgbFlatPreset(const CrtDisplayConfig &base) {
        CrtDisplayConfig next = base;
        next.setDisplayMode(CrtDisplayMode::Rgb15k);
        next.curvature = 0.0f;
        return next;
    }

    /// Returns a curved consumer Color RF TV preset with standard snow & interference enabled.
    static CrtDisplayConfig rfCurvedNoisePreset(const CrtDisplayConfig &base) {
        CrtDisplayConfig next = base;
        next.setDisplayMode(CrtDisplayMode::ColorRf);
        next.curvature = 1.0f;
        next.hvBloom = 1.0f;
        next.slotMask = 1.0f;
        next.rfSnow = 1.0f;
        next.rfSignal = 1.0f;
        return next;
    }

    /// Returns a calibrated 1990s Heisei RCA Composite TV preset (curved glass, 480i, fuller TV speaker).
    static CrtDisplayConfig heiseiCompositePreset(const CrtDisplayConfig &base) {
        CrtDisplayConfig next = base;
        next.setDisplayMode(CrtDisplayMode::HeiseiComposite);
        next.interlaced = true;
        next.curvature = 1.0f;
        next.hvBloom = 1.0f;
        next.slotMask = 1.0f;
        return next;
    }

    /// Returns a calibrated Sharp CZ-612D 31.5 kHz RGB monitor preset with 3D FST glass & bezel optics.
    static CrtDisplayConfig cz612d31kPreset(const CrtDisplayConfig &base) {
        CrtDisplayConfig next = base;
        next.setDisplayMode(CrtDisplayMode::Cz612d31k);
        next.curvature = 1.0f;
        next.hvBloom = 1.0f;
        next.slotMask = 1.0f;
        return next;
    }
};

/// Presentation modes for Famicom 3D System ($4016 OUT1 shutter) titles.
enum class Famicom3dViewMode : int {
    NakedCrt       = 0, // Normal 60 Hz unshuttered CRT (default)
    ShutterGlasses = 1, // HVC-031 TN-LCD 30 Hz shutter simulation
    ParallelSbs    = 2, // Side-by-side parallel stereo (L | R)
    CrossSbs       = 3  // Cross-eyed side-by-side stereo (R | L)
};

/// Deterministic hardware crash profiles shared between FreezeFrameGenerator and AudioPipeline.
enum class FreezeStyle : int {
    CleanTone = 0,
    MachineGunStutter,
    PaletteCorruption,
    VramGarbage,
    Count
};

/// Standard Famicom / NES Player 1 controller button order (matches libretro RETRO_DEVICE_ID_JOYPAD_*).
enum FamicomButton : int {
    FC_BTN_UP = 0,
    FC_BTN_DOWN,
    FC_BTN_LEFT,
    FC_BTN_RIGHT,
    FC_BTN_B,
    FC_BTN_A,
    FC_BTN_SELECT,
    FC_BTN_START,
    FC_BTN_COUNT
};

inline constexpr uint16_t kUnboundKeyCode = 0xFFFFu;

/// Platform-neutral slot holding up to three virtual key codes bound to one Famicom button.
struct KeyBindingGroup {
    uint16_t primary = kUnboundKeyCode;
    uint16_t alt1 = kUnboundKeyCode;
    uint16_t alt2 = kUnboundKeyCode;
};

/// Integer viewport bounds in backing-store pixels.
struct CrtViewportRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};
