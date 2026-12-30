#include "DistrhoUI.hpp"
#include "GlPanel.hpp"
#include "font/Michroma.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
START_NAMESPACE_DISTRHO

// Painel de rack 3U: display fluorescente (VFD) no centro, um fader. Grade de 980 x 272.
class PortadoraUI : public UI {
    static constexpr float W = 980, H = 272, FX = 846, TOP = 48, BOT = 200, MAXDB = 24, SX = 318, SW = 150, SY = 232, BX = 606, BW = 90, BY = 257, IX = 846, IY = 242;
    static constexpr int SEGS = GlPanel::kSegs;
public:
    PortadoraUI() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT) {
        createFontFromMemory("michroma", kMichroma, sizeof kMichroma, false);
        setGeometryConstraints(735, 204, true);
        last = Clock::now();
    }
protected:
    void parameterChanged(uint32_t i, float v) override {
        float* t = nullptr;
        switch (i) {
        case kDrive: t = &drive; break;
        case kMode: t = &mode; break;
        case kSat: t = &sat; break;
        case kSatType: t = &satType; break;
        case kBite: t = &bite; break;
        case kIron: t = &iron; break;
        case kPeaks: t = &peaks; break;
        case kOutL: case kOutR: t = &out[i - kOutL]; break;
        case kGainPos: case kGainNeg: t = &red[i - kGainPos]; break;
        default: return;
        }
        if (*t != v) { *t = v; awake = 0; }
    }
    // Anima so enquanto ha movimento: depois de 3 s parado, nao redesenha mais.
    void uiIdle() override {
        const auto now = Clock::now();
        const float dt = std::chrono::duration<float>(now - last).count();
        if (dt < 0.012f) return;
        last = now; if (awake > 3.f) return;
        awake += dt; step(std::min(dt, 0.1f)); repaint();
    }
    void onNanoDisplay() override {
        const float k = scaleNow(), ox = (getWidth() - W * k) / 2, oy = (getHeight() - H * k) / 2;
        st.fader = yOf(drive); st.sat = sat * 0.01f;
        const bool lit = gl.draw(st, getWidth(), getHeight(), ox, oy, k);
        save(); translate(ox, oy); scale(k, k);
        if (!lit) plain();
        fontFace("michroma");
        const Color print(188, 190, 186), teal(140, 255, 220), warm(255, 146, 108);

        // serigrafia do painel
        fillColor(print); textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        fontSize(17); textLetterSpacing(2.2f); text(64, 226, "PORTADORA", nullptr);
        fontSize(9.5f); textLetterSpacing(0.4f); text(64, 245, "Limiter de banda larga", nullptr);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE); fontSize(10); text(FX, 25, "Drive", nullptr);
        text(588, 232.5f, "Simétrico", nullptr); text(702, 232.5f, "Assimétrico", nullptr);
        fontSize(9.5f); textAlign(ALIGN_RIGHT | ALIGN_MIDDLE); text(SX - 14, SY + 0.5f, "Saturação", nullptr);
        { char b[8] = "Off"; if (sat > 0) std::snprintf(b, sizeof b, "%d%%", std::max(1, (int)std::lround(sat))); textAlign(ALIGN_LEFT | ALIGN_MIDDLE); text(SX + SW + 14, SY + 0.5f, b, nullptr); }
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        for (int i = 0; i < 2; ++i) {
            const float x = SX + 14 + 64 * i; const bool sel = i == (int)(satType + 0.5f);
            if (sel) glow(x, 256, 9.f, kTypes[i], Color(255, 178, 104), sat > 0 ? 1.f : 0.6f);
            else { fontSize(9.f); textLetterSpacing(0.5f); fillColor(Color(168, 170, 166)); text(x, 256, kTypes[i], nullptr); }
        }
        { // Mordida: so age no tipo RCA, por isso apaga nos outros casos
            const bool on = satType < 0.5f; const float a = on ? 1.f : 0.35f, x = BX + BW * bite * 0.01f;
            Color c = print; c.alpha = a; fillColor(c); fontSize(9.f); textLetterSpacing(0.4f);
            textAlign(ALIGN_RIGHT | ALIGN_MIDDLE); text(BX - 12, BY, "Mordida", nullptr);
            char b[16]; std::snprintf(b, sizeof b, "%d%%", (int)std::lround(bite)); textAlign(ALIGN_LEFT | ALIGN_MIDDLE); text(BX + BW + 12, BY, b, nullptr);
            beginPath(); rect(BX, BY - 1.5f, BW, 3); fillColor(Color(8, 8, 8)); fill();
            if (on && bite > 0) { beginPath(); rect(BX, BY - 1, x - BX, 2); fillColor(Color(255, 150, 70, sat > 0 ? 1.f : 0.5f)); fill(); }
            beginPath(); roundedRect(x - 5, BY - 7, 10, 14, 1.5f); fillColor(on ? Color(128, 130, 132) : Color(62, 64, 66)); fill();
            beginPath(); rect(x - 0.75f, BY - 7, 1.5f, 14); fillColor(Color(232, 228, 216, a)); fill();
            textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        }
        transformerButton(print);
        fillColor(print); fontSize(10); textLetterSpacing(0.4f);
        for (int d = 0; d <= 24; d += 3) {
            const float y = yOf((float)d); const bool major = d % 6 == 0;
            beginPath(); rect(FX + 32, y - 0.5f, major ? 11 : 6, 1); fill();
            if (major) { char b[8]; std::snprintf(b, sizeof b, "%d", d); textAlign(ALIGN_LEFT | ALIGN_MIDDLE); text(FX + 49, y, b, nullptr); }
        }
        // letras acesas do display
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        glow(84, 56, 10, "L", teal); glow(84, 96, 10, "R", teal); glow(84, 133, 10, "+", warm); glow(84, 147, 10, "-", warm);
        static const struct { int seg; const char* t; } lev[] = {{0, "-40"}, {5, "-30"}, {11, "-20"}, {16, "-15"}, {22, "-10"}, {26, "-7"}, {30, "-5"}, {34, "-3"}, {38, "-1"}, {40, "0"}};
        for (const auto& m : lev) glow(104.f + 12 * m.seg - (m.seg ? 1 : -6), 76, 9.5f, m.t, m.seg >= 34 ? warm : teal);
        for (int d = 0; d <= 18; d += 3) { char b[12]; std::snprintf(b, sizeof b, "%d", d); glow(104.f + 24 * d + (d ? -1 : 4), 165, 9.5f, b, warm); }
        glow(344, 184, 9.f, "Redução de ganho, dB", warm); glow(344, 37, 9.f, "Saída, dB abaixo do teto", teal);
        glow(676, 43, 9.5f, "Drive", teal); glow(676, 122, 9.5f, "dB", teal);
        glow(676, 160.5f, 10.5f, "Peak", st.peak > 0.3f ? Color(255, 226, 208) : warm, 0.35f + 0.65f * std::min(1.f, st.peak));
        restore();
    }
    bool onMouse(const MouseEvent& e) override {
        if (e.button != 1) return false;
        if (!e.press) { if (satDrag) { satDrag = false; editParameter(kSat, false); return true; } if (biteDrag) { biteDrag = false; editParameter(kBite, false); return true; } if (!drag) return false; drag = false; editParameter(kDrive, false); return true; }
        const float k = scaleNow(), x = ((float)e.pos.getX() - (getWidth() - W * k) / 2) / k, y = ((float)e.pos.getY() - (getHeight() - H * k) / 2) / k;
        if (y > 219 && y < 245 && x > 528 && x < 746) {
            const float m = x > 637 ? 1.f : 0.f;
            if (m != mode) { editParameter(kMode, true); mode = m; setParameterValue(kMode, m); editParameter(kMode, false); awake = 0; }
            return true;
        }
        if (std::fabs(x - IX) < 23 && std::fabs(y - IY) < 17) {
            editParameter(kIron, true); iron = iron > 0.5f ? 0.f : 1.f; setParameterValue(kIron, iron); editParameter(kIron, false); awake = 0; return true;
        }
        if (y > 247 && y < 268 && x > SX - 14 && x < SX + 108) {
            const float v = x > SX + 46 ? 1.f : 0.f;
            if (v != satType) { editParameter(kSatType, true); satType = v; setParameterValue(kSatType, v); editParameter(kSatType, false); awake = 0; }
            return true;
        }
        if (y > 246 && y < 270 && x > BX - 10 && x < BX + BW + 10) {
            const bool dbl = e.time - lastBite < 300; lastBite = e.time;
            editParameter(kBite, true); biteDrag = true;
            if (dbl) setBite(0); else if (std::fabs(x - BX - BW * bite * 0.01f) > 6) setBite((x - BX) / BW * 100);
            lastX = (float)e.pos.getX(); rawBite = bite; return true;
        }
        if (x > SX - 12 && x < SX + SW + 12 && std::fabs(y - SY) < 13) {
            const bool dbl = e.time - lastSat < 300; lastSat = e.time;
            editParameter(kSat, true); satDrag = true;
            if (dbl) setSat(0); else if (std::fabs(x - SX - SW * sat * 0.01f) > 9) setSat((x - SX) / SW * 100);
            lastX = (float)e.pos.getX(); rawSat = sat; return true;
        }
        if (x < FX - 34 || x > FX + 75 || y < TOP - 18 || y > BOT + 18) return false;
        const bool dbl = e.time - lastClick < 300; lastClick = e.time;
        editParameter(kDrive, true); drag = true;
        if (dbl) set(0); else if (std::fabs(y - yOf(drive)) > 16) set(dbOf(y));
        lastY = (float)e.pos.getY(); raw = drive; return true;
    }
    bool onMotion(const MotionEvent& e) override {
        if (satDrag) {
            const float dx = (float)e.pos.getX() - lastX; lastX = (float)e.pos.getX();
            rawSat += dx / scaleNow() / SW * 100 * ((e.mod & kModifierShift) ? 0.1f : 1.0f); setSat(rawSat); return true;
        }
        if (biteDrag) {
            const float dx = (float)e.pos.getX() - lastX; lastX = (float)e.pos.getX();
            rawBite += dx / scaleNow() / BW * 100 * ((e.mod & kModifierShift) ? 0.1f : 1.0f); setBite(rawBite); return true;
        }
        if (!drag) return false;
        const float dy = (float)e.pos.getY() - lastY; lastY = (float)e.pos.getY();
        raw -= dy / scaleNow() / (BOT - TOP) * MAXDB * ((e.mod & kModifierShift) ? 0.1f : 1.0f);
        set(raw); return true;
    }
    bool onScroll(const ScrollEvent& e) override {
        const float k = scaleNow(), x = ((float)e.pos.getX() - (getWidth() - W * k) / 2) / k, y = ((float)e.pos.getY() - (getHeight() - H * k) / 2) / k;
        if (x > 528 && x < 746 && y > 246) { editParameter(kBite, true); setBite(bite + (float)e.delta.getY() * ((e.mod & kModifierShift) ? 1.f : 5.f)); editParameter(kBite, false); return true; }
        if (x > 230 && x < 522 && y > 215) { editParameter(kSat, true); setSat(sat + (float)e.delta.getY() * ((e.mod & kModifierShift) ? 1.f : 5.f)); editParameter(kSat, false); return true; }
        editParameter(kDrive, true); set(drive + (float)e.delta.getY() * ((e.mod & kModifierShift) ? 0.1f : 0.5f)); editParameter(kDrive, false); return true;
    }
private:
    static constexpr const char* kTypes[2] = {"RCA", "Além"};
    using Clock = std::chrono::steady_clock;

    // Fosforo: acende quase na hora e apaga aos poucos. A cauda e o que da movimento a luz.
    static void phosphor(float& v, float target, float dt) { v += (target - v) * (1 - std::exp(-dt / (target > v ? 0.006f : 0.075f))); if (v < 0.002f) v = 0; }

    void step(float dt) {
        static const float db[] = {-40, -30, -20, -15, -10, -7, -5, -3, -1, 0}, at[] = {0, 5, 11, 16, 22, 26, 30, 34, 38, 40};
        for (int c = 0; c < 2; ++c) {
            const float v = out[c] + 1.0f; // 0 = teto de -1 dBTP
            float n = 0;
            for (int i = 1; i < 10; ++i) if (v >= db[i - 1]) n = at[i - 1] + (at[i] - at[i - 1]) * std::min(1.f, (v - db[i - 1]) / (db[i] - db[i - 1]));
            const int lit = (int)(n + 0.35f);
            if (lit >= hold[c]) { hold[c] = lit; holdT[c] = 1.2f; } else if ((holdT[c] -= dt) < 0) { hold[c] = std::max(lit, hold[c] - 1); holdT[c] = 0.03f; }
            for (int i = 0; i < SEGS; ++i) phosphor(st.seg[c][i], i < lit ? 1.f + 0.35f * i / SEGS : (i == hold[c] - 1 ? 1.25f : 0.f), dt);
            const int r = (int)(red[c] * 2 + 0.5f);
            for (int i = 0; i < SEGS; ++i) phosphor(st.seg[2 + c][i], i < r ? 1.f : 0.f, dt);
            if (hold[c] > 0) awake = std::min(awake, 1.f); // o pico retido ainda vai cair
        }
        phosphor(st.peak, peaks > 0.3f ? std::min(1.6f, 0.7f + peaks * 0.25f) : 0.f, dt);
        phosphor(st.asym, mode, dt); phosphor(ironLit, iron, dt);
        static const int num[10] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
        const int t = (int)std::lround(drive * 10), dig[3] = {t / 100, t / 10 % 10, t % 10};
        for (int d = 0; d < 3; ++d) for (int s = 0; s < 7; ++s) phosphor(st.digit[d * 7 + s], (d || dig[0]) && (num[dig[d]] >> s & 1) ? 1.f : 0.f, dt);
        st.time = std::fmod(st.time + dt, 61.f);
    }
    // Botao iluminado: duas bobinas e o nucleo, o simbolo de um transformador.
    void transformerButton(Color print) {
        const float l = ironLit;
        if (l > 0) { beginPath(); rect(IX - 60, IY - 50, 120, 90); fillPaint(boxGradient(IX - 20, IY - 13, 40, 26, 6, 26, Color(1.f, 0.62f, 0.25f, 0.42f * l), Color(1.f, 0.5f, 0.15f, 0.f))); fill(); }
        beginPath(); roundedRect(IX - 22, IY - 15, 44, 30, 3); fillColor(Color(10, 10, 11)); fill();
        beginPath(); roundedRect(IX - 20, IY - 13, 40, 26, 2.5f);
        fillPaint(linearGradient(IX, IY - 13, IX, IY + 13, Color(0.25f + 0.75f * l, 0.26f + 0.50f * l, 0.27f + 0.15f * l), Color(0.15f + 0.77f * l, 0.155f + 0.37f * l, 0.16f + 0.03f * l))); fill();
        strokeColor(Color(0.62f - 0.50f * l, 0.62f - 0.55f * l, 0.60f - 0.57f * l)); strokeWidth(1.4f); lineCap(ROUND);
        for (int s = -1; s <= 1; s += 2) {
            beginPath();
            for (int i = 0; i < 3; ++i) { const float y = IY - 6 + 6 * i; moveTo(IX + s * 6, y - 3); bezierTo(IX + s * 1.6f, y - 3, IX + s * 1.6f, y + 3, IX + s * 6, y + 3); }
            moveTo(IX + s * 6, IY - 9); lineTo(IX + s * 12, IY - 9); moveTo(IX + s * 6, IY + 9); lineTo(IX + s * 12, IY + 9); stroke();
            beginPath(); moveTo(IX + s * 1.0f, IY - 9); lineTo(IX + s * 1.0f, IY + 9); strokeWidth(0.9f); stroke(); strokeWidth(1.4f);
        }
        fillColor(print); fontSize(9.5f); textLetterSpacing(0.4f); textAlign(ALIGN_RIGHT | ALIGN_MIDDLE); text(IX - 30, IY, "Ferro", nullptr);
    }
    void glow(float x, float y, float size, const char* t, Color c, float a = 1) {
        fontSize(size); textLetterSpacing(0.5f);
        c.alpha = 0.55f * a; fillColor(c); fontBlur(5); text(x, y, t, nullptr);
        c.alpha = 0.95f * a; fillColor(c); fontBlur(0); text(x, y, t, nullptr);
    }
    // Sem shader (driver antigo): mesmo painel, sem luz.
    void plain() {
        beginPath(); rect(0, 0, W, H); fillColor(Color(38, 40, 42)); fill();
        beginPath(); rect(64, 26, 684, 170); fillColor(Color(8, 14, 14)); fill();
        for (int r = 0; r < 4; ++r) for (int i = 0; i < SEGS; ++i) {
            const float a = 0.08f + 0.92f * std::min(1.f, st.seg[r][i]);
            beginPath(); rect(104.f + 12 * i, GlPanel::rowY[r], 9.6f, GlPanel::rowH[r]);
            fillColor(GlPanel::isRed(r, i) ? Color(1.f, 0.35f, 0.2f, a) : Color(0.4f, 1.f, 0.8f, a)); fill();
        }
        char b[16]; std::snprintf(b, sizeof b, "%.1f", drive); fontFace("michroma"); textAlign(ALIGN_CENTER | ALIGN_MIDDLE); fontSize(24); fillColor(Color(120, 255, 214)); text(676, 82, b, nullptr);
        beginPath(); rect(FX - 3, TOP - 10, 6, BOT - TOP + 20); fillColor(Color(8, 8, 8)); fill();
        beginPath(); rect(FX - 24, yOf(drive) - 15, 48, 30); fillColor(Color(90, 92, 94)); fill();
        beginPath(); rect(FX - 24, yOf(drive) - 1, 48, 2); fillColor(Color(230, 226, 214)); fill();
        beginPath(); rect(SX, SY - 2, SW, 4); fillColor(Color(8, 8, 8)); fill();
        beginPath(); rect(SX - 8 + SW * sat * 0.01f, SY - 10, 16, 20); fillColor(Color(200, 120, 70)); fill();
        beginPath(); rect(mode > 0.5f ? 642 : 528, 221, 104, 22); fillColor(Color(90, 60, 40)); fill();
    }
    float scaleNow() const { return std::min(getWidth() / W, getHeight() / H); }
    static float yOf(float d) { return BOT - d / MAXDB * (BOT - TOP); }
    static float dbOf(float y) { return (BOT - y) / (BOT - TOP) * MAXDB; }
    void set(float v) { v = std::max(0.f, std::min(MAXDB, v)); if (v == drive) return; drive = v; awake = 0; setParameterValue(kDrive, v); }

    void setSat(float v) { v = std::max(0.f, std::min(100.f, v)); if (v == sat) return; sat = v; awake = 0; setParameterValue(kSat, v); }

    void setBite(float v) { v = std::max(0.f, std::min(100.f, v)); if (v == bite) return; bite = v; awake = 0; setParameterValue(kBite, v); }

    GlPanel gl; GlPanel::State st;
    float drive = 0, mode = 0, sat = 0, satType = 1, bite = 0, iron = 0, ironLit = 0, rawBite = 0, rawSat = 0, lastX = 0, peaks = 0, out[2] = {-60, -60}, red[2] = {0, 0};
    int hold[2] = {0, 0}; float holdT[2] = {0, 0}, awake = 0;
    float raw = 0, lastY = 0; uint lastClick = 0; uint lastSat = 0, lastBite = 0; bool drag = false, satDrag = false, biteDrag = false; Clock::time_point last;
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PortadoraUI)
};
UI* createUI() { return new PortadoraUI(); }
END_NAMESPACE_DISTRHO
