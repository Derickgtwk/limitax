#include "DistrhoUI.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
START_NAMESPACE_DISTRHO

// Painel de rack: um fader, um medidor. Desenhado numa grade de 260 x 520 e escalado.
class PortadoraUI : public UI {
    static constexpr float W = 260, H = 520, TOP = 92, BOT = 396, FX = 92, MX = 186, MAXDB = 24, METER = 18, SW = 459;
public:
    PortadoraUI() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT) { loadSharedResources(); setGeometryConstraints(208, 416, true); }
protected:
    void parameterChanged(uint32_t i, float v) override {
        float& t = i == kDrive ? drive : i == kGain ? gain : i == kPeaks ? peaks : mode;
        if (t != v) { t = v; repaint(); }
    }
    void onNanoDisplay() override {
        const float k = std::min(getWidth() / W, getHeight() / H);
        const Color panel(38, 42, 41), ink(226, 221, 205), dim(172, 174, 163), slot(20, 23, 22), amber(236, 158, 62), red(214, 78, 52);
        beginPath(); rect(0, 0, getWidth(), getHeight()); fillColor(panel); fill();
        save(); translate((getWidth() - W * k) / 2, (getHeight() - H * k) / 2); scale(k, k);
        fontFace(NANOVG_DEJAVU_SANS_TTF);

        fillColor(ink); fontSize(19); textAlign(ALIGN_LEFT | ALIGN_MIDDLE); text(24, 32, "Portadora", nullptr);
        beginPath(); rect(24, 52, W - 48, 1); fillColor(Color(70, 75, 72)); fill();
        fillColor(dim); fontSize(11.5f); textAlign(ALIGN_CENTER | ALIGN_MIDDLE); text(FX, 72, "Drive", nullptr); text(MX + 3, 72, "Redução", nullptr);

        // escala e trilho do fader
        for (int d = 0; d <= 24; d += 3) {
            const float y = yOf((float)d); const bool major = d % 6 == 0;
            beginPath(); rect(FX - 33, y - 0.5f, major ? 13 : 7, 1); fillColor(dim); fill();
            if (major) { char b[8]; std::snprintf(b, sizeof b, "%d", d); fontSize(11.5f); textAlign(ALIGN_RIGHT | ALIGN_MIDDLE); text(FX - 40, y, b, nullptr); }
        }
        beginPath(); roundedRect(FX - 3, TOP - 6, 6, BOT - TOP + 12, 3); fillColor(slot); fill();
        const float y = yOf(drive);
        beginPath(); roundedRect(FX - 22, y - 17, 44, 34, 4); fillColor(Color(12, 14, 13)); fill();
        beginPath(); roundedRect(FX - 21, y - 16, 42, 31, 3); fillColor(ink); fill();
        beginPath(); rect(FX - 21, y - 1, 42, 2); fillColor(red); fill();

        // medidor: desce do alto, como agulha de reducao. Ambar = ganho, vermelho = picos.
        beginPath(); rect(MX - 8, TOP, 14, BOT - TOP); fillColor(slot); fill();
        beginPath(); rect(MX + 10, TOP, 5, BOT - TOP); fillColor(slot); fill();
        const float s = (BOT - TOP) / METER;
        if (gain > 0.01f)  { beginPath(); rect(MX - 8, TOP, 14, std::min(gain, METER) * s); fillColor(amber); fill(); }
        if (peaks > 0.01f) { beginPath(); rect(MX + 10, TOP, 5, std::min(peaks, METER) * s); fillColor(red); fill(); }
        fillColor(dim); fontSize(11.5f); textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        for (int d = 0; d <= (int)METER; d += 3) { char b[8]; std::snprintf(b, sizeof b, "%d", d); text(MX + 21, TOP + d * s, b, nullptr); }

        char b[24]; std::snprintf(b, sizeof b, "%.1f dB", drive);
        fillColor(ink); fontSize(20); textAlign(ALIGN_CENTER | ALIGN_MIDDLE); text(FX, 432, b, nullptr);
        fontSize(12.5f);
        std::snprintf(b, sizeof b, "Ganho %.1f", gain);  fillColor(amber); text(MX + 3, 424, b, nullptr);
        std::snprintf(b, sizeof b, "Picos %.1f", peaks); fillColor(Color(240, 118, 92)); text(MX + 3, 441, b, nullptr);
        // chave de modo
        beginPath(); roundedRect(24, SW, W - 48, 28, 4); fillColor(slot); fill();
        const bool asym = mode > 0.5f;
        beginPath(); roundedRect(asym ? W / 2 + 2 : 26, SW + 2, W / 2 - 28, 24, 3); fillColor(ink); fill();
        fontSize(12.5f);
        fillColor(asym ? dim : slot); text(24 + (W - 48) / 4, SW + 14, "Simétrico", nullptr);
        fillColor(asym ? slot : dim); text(24 + (W - 48) * 3 / 4, SW + 14, "Assimétrico", nullptr);
        fillColor(dim); fontSize(11); text(W / 2, 503, "Teto fixo em -1 dBTP", nullptr);
        restore();
    }
    bool onMouse(const MouseEvent& e) override {
        if (e.button != 1) return false;
        if (!e.press) { if (!drag) return false; drag = false; editParameter(kDrive, false); return true; }
        const float k = scaleNow(), x = ((float)e.pos.getX() - (getWidth() - W * k) / 2) / k, y = ((float)e.pos.getY() - (getHeight() - H * k) / 2) / k;
        if (y >= SW && y <= SW + 28 && x >= 24 && x <= W - 24) {
            const float m = x > W / 2 ? 1.f : 0.f;
            if (m != mode) { editParameter(kMode, true); mode = m; setParameterValue(kMode, m); editParameter(kMode, false); repaint(); }
            return true;
        }
        if (x < FX - 45 || x > FX + 32 || y < TOP - 20 || y > BOT + 20) return false;
        const bool dbl = e.time - lastClick < 300; lastClick = e.time;
        editParameter(kDrive, true); drag = true;
        if (dbl) set(0); else if (std::fabs(y - yOf(drive)) > 18) set(dbOf(y));
        lastY = (float)e.pos.getY(); raw = drive; return true;
    }
    bool onMotion(const MotionEvent& e) override {
        if (!drag) return false;
        const float dy = (float)e.pos.getY() - lastY; lastY = (float)e.pos.getY();
        raw -= dy / scaleNow() / (BOT - TOP) * MAXDB * ((e.mod & kModifierShift) ? 0.1f : 1.0f);
        set(raw); return true;
    }
    bool onScroll(const ScrollEvent& e) override {
        editParameter(kDrive, true); set(drive + (float)e.delta.getY() * ((e.mod & kModifierShift) ? 0.1f : 0.5f)); editParameter(kDrive, false); return true;
    }
private:
    float scaleNow() const { return std::min(getWidth() / W, getHeight() / H); }
    static float yOf(float d) { return BOT - d / MAXDB * (BOT - TOP); }
    static float dbOf(float y) { return (BOT - y) / (BOT - TOP) * MAXDB; }
    void set(float v) { v = std::max(0.f, std::min(MAXDB, v)); if (v == drive) return; drive = v; setParameterValue(kDrive, v); repaint(); }
    float drive = 0, mode = 0, gain = 0, peaks = 0, raw = 0, lastY = 0; uint lastClick = 0; bool drag = false;
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PortadoraUI)
};
UI* createUI() { return new PortadoraUI(); }
END_NAMESPACE_DISTRHO
