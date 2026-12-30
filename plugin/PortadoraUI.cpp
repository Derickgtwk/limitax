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
    static constexpr float W = 980, H = 272, FX0 = 104, FX1 = 584, FY = 231, MAXDB = 24;      // Drive
    static constexpr float SX = 762, SW = 114, SY = 170, BX = 762, BW = 114, BY = 199;         // Saturacao, Mordida
    static constexpr float KL = 745, KR = 865, KW = 55, KH = 13, K1 = 45, K2 = 91, K3 = 131, KC = 805, KWIDE = 115; // teclas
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
        case kSatMeter: t = &made; break;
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
        st.fader = xOf(drive); st.sat = sat * 0.01f; st.bite = bite * 0.01f;
        const bool lit = gl.draw(st, getWidth(), getHeight(), ox, oy, k);
        save(); translate(ox, oy); scale(k, k);
        if (!lit) plain();
        fontFace("michroma");
        const Color print(188, 190, 186), teal(140, 255, 220), warm(255, 146, 108);

        // serigrafia do painel
        char b[16];
        fillColor(print); textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        fontSize(17); textLetterSpacing(2.2f); text(KC, 234, "PORTADORA", nullptr);
        fontSize(9.3f); textLetterSpacing(0.3f); text(KC, 251, "Limiter de banda larga", nullptr);
        text(KC, 24, "Limiter", nullptr); text(KC, 68, "Saturação", nullptr);
        for (int side = -1; side <= 1; side += 2) for (float y : {24.f, 68.f}) { beginPath(); rect(side < 0 ? KC - 114 : KC + 40, y - 0.5f, 74, 1); fillColor(Color(188, 190, 186, 0.45f)); fill(); }
        fillColor(print); textAlign(ALIGN_RIGHT | ALIGN_MIDDLE); text(FX0 - 27, FY, "Drive", nullptr);
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE); text(688, SY, "Saturação", nullptr);
        if (sat > 0) std::snprintf(b, sizeof b, "%d%%", std::max(1, (int)std::lround(sat))); else std::snprintf(b, sizeof b, "Off");
        text(SX + SW + 14, SY, b, nullptr);
        { Color c = print; if (sat <= 0) c.alpha = 0.4f; fillColor(c); text(688, BY, "Mordida", nullptr); std::snprintf(b, sizeof b, "%d%%", (int)std::lround(bite)); text(BX + BW + 14, BY, b, nullptr); }
        // escala do Drive
        fillColor(print); fontSize(8.f); textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        for (int d = 0; d <= 24; ++d) {
            const float x = xOf((float)d); const bool major = d % 3 == 0;
            beginPath(); rect(x - 0.5f, FY + 17, 1, major ? 5 : 3); fillColor(Color(188, 190, 186, major ? 1.f : 0.5f)); fill();
            if (major) { std::snprintf(b, sizeof b, "%d", d); fillColor(print); text(x, FY + 27, b, nullptr); }
        }
        // legendas das teclas: claras quando apagadas, escuras contra a luz quando acesas
        const float lamp = 0.30f + 0.70f * st.satOn;
        legend(KL, K1, "Simétrico", 1 - st.asym); legend(KR, K1, "Assimétrico", st.asym);
        legend(KL, K2, "RCA", (1 - st.type) * lamp); legend(KR, K2, "Além", st.type * lamp); legend(KC, K3, "Transformador", st.iron);

        // letras acesas do display
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        const Color amber(255, 196, 120);
        glow(84, 46, 10, "L", teal); glow(84, 66, 10, "R", teal); glow(84, 103, 10, "+", warm); glow(84, 115, 10, "-", warm); glow(84, 157, 10, "%", amber);
        static const struct { int seg; const char* t; } lev[] = {{0, "-40"}, {5, "-30"}, {11, "-20"}, {16, "-15"}, {22, "-10"}, {26, "-7"}, {30, "-5"}, {34, "-3"}, {38, "-1"}, {40, "0"}};
        for (const auto& m : lev) glow(104.f + 12 * m.seg - (m.seg ? 1 : -6), 82, 9.f, m.t, m.seg >= 34 ? warm : teal);
        for (int d = 0; d <= 18; d += 3) { std::snprintf(b, sizeof b, "%d", d); glow(104.f + 24 * d + (d ? -1 : 4), 130, 9.f, b, warm); }
        static const struct { int seg; const char* t; } pct[] = {{0, "0.1"}, {8, "0.3"}, {16, "1"}, {24, "3"}, {32, "10"}, {40, "30"}};
        for (const auto& m : pct) glow(104.f + 12 * m.seg + (m.seg ? -1 : 7), 174, 9.f, m.t, m.seg >= 32 ? warm : amber);
        glow(624, 50, 9.f, "Saída", teal); glow(624, 62, 8.f, "dB", teal, 0.7f); glow(624, 103, 9.f, "Redução", warm); glow(624, 152, 8.4f, "Saturação", amber); glow(624, 164, 8.f, "criada", amber, 0.7f);
        glow(624, 124.5f, 9.f, "Peak", st.peak > 0.3f ? Color(255, 226, 208) : warm, 0.35f + 0.65f * std::min(1.f, st.peak));
        restore();
    }
    bool onMouse(const MouseEvent& e) override {
        if (e.button != 1) return false;
        if (!e.press) { if (satDrag) { satDrag = false; editParameter(kSat, false); return true; } if (biteDrag) { biteDrag = false; editParameter(kBite, false); return true; } if (!drag) return false; drag = false; editParameter(kDrive, false); return true; }
        const float k = scaleNow(), x = ((float)e.pos.getX() - (getWidth() - W * k) / 2) / k, y = ((float)e.pos.getY() - (getHeight() - H * k) / 2) / k;
        if (std::fabs(y - K1) < KH + 3 && (hit(x, KL) || hit(x, KR))) { choose(kMode, mode, hit(x, KR) ? 1.f : 0.f); return true; }
        if (std::fabs(y - K2) < KH + 3 && (hit(x, KL) || hit(x, KR))) { choose(kSatType, satType, hit(x, KR) ? 1.f : 0.f); return true; }
        if (std::fabs(y - K3) < KH + 3 && std::fabs(x - KC) < KWIDE + 3) { choose(kIron, iron, iron > 0.5f ? 0.f : 1.f); return true; }
        if (std::fabs(y - BY) < 14 && x > BX - 10 && x < BX + BW + 10) {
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
        if (x < FX0 - 26 || x > FX1 + 26 || std::fabs(y - FY) > 24) return false;
        const bool dbl = e.time - lastClick < 300; lastClick = e.time;
        editParameter(kDrive, true); drag = true;
        if (dbl) set(0); else if (std::fabs(x - xOf(drive)) > 23) set((x - FX0) / (FX1 - FX0) * MAXDB);
        lastX = (float)e.pos.getX(); raw = drive; return true;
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
        const float dx = (float)e.pos.getX() - lastX; lastX = (float)e.pos.getX();
        raw += dx / scaleNow() / (FX1 - FX0) * MAXDB * ((e.mod & kModifierShift) ? 0.1f : 1.0f);
        set(raw); return true;
    }
    bool onScroll(const ScrollEvent& e) override {
        const float k = scaleNow(), x = ((float)e.pos.getX() - (getWidth() - W * k) / 2) / k, y = ((float)e.pos.getY() - (getHeight() - H * k) / 2) / k;
        if (x > 676 && std::fabs(y - BY) < 15) { editParameter(kBite, true); setBite(bite + (float)e.delta.getY() * ((e.mod & kModifierShift) ? 1.f : 5.f)); editParameter(kBite, false); return true; }
        if (x > 676 && std::fabs(y - SY) < 15) { editParameter(kSat, true); setSat(sat + (float)e.delta.getY() * ((e.mod & kModifierShift) ? 1.f : 5.f)); editParameter(kSat, false); return true; }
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
        { // escala logaritmica: 16 segmentos por decada, de 0,1% a 30%
            const int lit = made > 0.1f ? std::min((int)SEGS, (int)(16 * std::log10(made / 0.1f) + 0.5f)) : 0;
            if (lit >= hold[2]) { hold[2] = lit; holdT[2] = 0.8f; } else if ((holdT[2] -= dt) < 0) { hold[2] = std::max(lit, hold[2] - 1); holdT[2] = 0.03f; }
            for (int i = 0; i < SEGS; ++i) phosphor(st.seg[4][i], i < lit ? 1.f : (i == hold[2] - 1 ? 1.2f : 0.f), dt);
            if (hold[2] > 0) awake = std::min(awake, 1.f);
        }
        phosphor(st.type, satType, dt); phosphor(st.satOn, sat > 0 ? 1.f : 0.f, dt);
        phosphor(st.peak, peaks > 0.3f ? std::min(1.6f, 0.7f + peaks * 0.25f) : 0.f, dt);
        phosphor(st.asym, mode, dt); phosphor(st.iron, iron, dt);
        static const int num[10] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
        const int t = (int)std::lround(drive * 10), dig[3] = {t / 100, t / 10 % 10, t % 10};
        for (int d = 0; d < 3; ++d) for (int s = 0; s < 7; ++s) phosphor(st.digit[d * 7 + s], (d || dig[0]) && (num[dig[d]] >> s & 1) ? 1.f : 0.f, dt);
        st.time = std::fmod(st.time + dt, 61.f);
    }
    void glow(float x, float y, float size, const char* t, Color c, float a = 1) {
        fontSize(size); textLetterSpacing(0.5f);
        c.alpha = 0.55f * a; fillColor(c); fontBlur(5); text(x, y, t, nullptr);
        c.alpha = 0.95f * a; fillColor(c); fontBlur(0); text(x, y, t, nullptr);
    }
    // Sem shader (driver antigo): mesmo painel, sem luz.
    void plain() {
        beginPath(); rect(0, 0, W, H); fillColor(Color(38, 40, 42)); fill();
        beginPath(); rect(64, 22, 600, 176); fillColor(Color(8, 14, 14)); fill();
        for (int r = 0; r < GlPanel::kRows; ++r) for (int i = 0; i < SEGS; ++i) {
            const float a = 0.08f + 0.92f * std::min(1.f, st.seg[r][i]);
            beginPath(); rect(104.f + 12 * i, GlPanel::rowY[r], 9.6f, GlPanel::rowH[r]);
            fillColor(GlPanel::isRed(r, i) ? Color(1.f, 0.35f, 0.2f, a) : Color(0.4f, 1.f, 0.8f, a)); fill();
        }
        const auto bar = [this](float x, float y, float w, float h, Color c) { beginPath(); rect(x - w / 2, y - h / 2, w, h); fillColor(c); fill(); };
        char b[16]; std::snprintf(b, sizeof b, "%.1f", drive); fontFace("michroma"); textAlign(ALIGN_CENTER | ALIGN_MIDDLE); fontSize(14); bar(639, FY, 50, 30, Color(8, 14, 14)); fillColor(Color(120, 255, 214)); text(639, FY, b, nullptr);
        bar(344, FY, 504, 6, Color(8, 8, 8)); bar(xOf(drive), FY, 46, 27, Color(90, 92, 94)); bar(xOf(drive), FY, 2, 27, Color(230, 226, 214));
        const Color dark(46, 48, 50), lit(230, 120, 40);
        bar(KL, K1, 2 * KW, 2 * KH, mode < 0.5f ? lit : dark); bar(KR, K1, 2 * KW, 2 * KH, mode < 0.5f ? dark : lit);
        bar(KL, K2, 2 * KW, 2 * KH, satType < 0.5f ? lit : dark); bar(KR, K2, 2 * KW, 2 * KH, satType < 0.5f ? dark : lit); bar(KC, K3, 2 * KWIDE, 2 * KH, iron > 0.5f ? lit : dark);
        bar(SX + SW / 2, SY, SW, 4, Color(8, 8, 8)); bar(SX + SW * sat * 0.01f, SY, 16, 19, Color(200, 120, 70)); bar(BX + BW / 2, BY, BW, 4, Color(8, 8, 8)); bar(BX + BW * bite * 0.01f, BY, 16, 19, Color(200, 120, 70));
    }
    float scaleNow() const { return std::min(getWidth() / W, getHeight() / H); }
    static float xOf(float d) { return FX0 + d / MAXDB * (FX1 - FX0); }
    static bool hit(float x, float at) { return std::fabs(x - at) < KW + 3; }
    void choose(uint32_t id, float& now, float v) { if (v == now) return; editParameter(id, true); now = v; setParameterValue(id, v); editParameter(id, false); awake = 0; }
    void legend(float x, float y, const char* t, float on) {
        on = std::max(0.f, std::min(1.f, on * 3.3f)); fontSize(9.f); textLetterSpacing(0.5f); textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        const auto m = [on](float a, float b) { return a + (b - a) * on; };
        fillColor(Color(m(0.74f, 0.13f), m(0.75f, 0.035f), m(0.73f, 0.f))); text(x, y + on * 0.8f + 0.5f, t, nullptr);
    }
    void set(float v) { v = std::max(0.f, std::min(MAXDB, v)); if (v == drive) return; drive = v; awake = 0; setParameterValue(kDrive, v); }

    void setSat(float v) { v = std::max(0.f, std::min(100.f, v)); if (v == sat) return; sat = v; awake = 0; setParameterValue(kSat, v); }

    void setBite(float v) { v = std::max(0.f, std::min(100.f, v)); if (v == bite) return; bite = v; awake = 0; setParameterValue(kBite, v); }

    GlPanel gl; GlPanel::State st;
    float drive = 0, mode = 0, sat = 0, satType = 1, bite = 0, iron = 0, rawBite = 0, rawSat = 0, lastX = 0, peaks = 0, out[2] = {-60, -60}, red[2] = {0, 0};
    int hold[3] = {0, 0, 0}; float holdT[3] = {0, 0, 0}, made = 0, awake = 0;
    float raw = 0; uint lastClick = 0; uint lastSat = 0, lastBite = 0; bool drag = false, satDrag = false, biteDrag = false; Clock::time_point last;
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PortadoraUI)
};
UI* createUI() { return new PortadoraUI(); }
END_NAMESPACE_DISTRHO
