#include "DistrhoUI.hpp"
#include "GlPanel.hpp"
#include "font/Michroma.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
START_NAMESPACE_DISTRHO

// Painel no espirito dos tape decks do comeco dos anos 80: faixa de vidro preto com display
// fluorescente, aluminio champanhe, teclas leitosas iluminadas. Grade de 980 x 292.
class PortadoraUI : public UI {
    static constexpr float W = 980, H = 292, FX0 = 104, FX1 = 440, TY = 182, FY = 246, MAXDB = 24, ABUSE = 12; // Threshold e Gain, 14 px por dB
    static constexpr float SX = 518, BX = 757, SW = 186, BW = 186, SY = 254, BY = 254;         // Saturacao, Mordida
    static constexpr float KY = 176, KH = 26, KW = 30, K1L = 541, K1R = 602, K2L = 690, K2R = 751, K3 = 837, K4 = 921, K3W = 28; // teclas
    static constexpr float AX = 569.1f, AP = 107.25f, AY = 130, AW = 53.1f, AH = 8;             // algoritmos
    static constexpr int SEGS = GlPanel::kSegs;
public:
    PortadoraUI() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT) {
        createFontFromMemory("michroma", kMichroma, sizeof kMichroma, false);
        setGeometryConstraints(735, 219, true);
        last = Clock::now();
    }
protected:
    void parameterChanged(uint32_t i, float v) override {
        float* t = nullptr;
        switch (i) {
        case kDrive: t = &drive; break;
        case kThreshold: t = &thresh; break;
        case kMode: t = &mode; break;
        case kSat: t = &sat; break;
        case kSatType: t = &satType; break;
        case kBite: t = &bite; break;
        case kBypass: t = &bypass; break;
        case kAlgo: t = &algo; break;
        case kIron: t = &iron; break;
        case kPeaks: t = &peaks; break;
        case kSatMeterL: case kSatMeterR: t = &made[i - kSatMeterL]; break;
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
        st.fader = xOf(drive); st.thresh = xOf(MAXDB + thresh); st.sat = sat * 0.01f; st.bite = bite * 0.01f;
        const bool lit = gl.draw(st, getWidth(), getHeight(), ox, oy, k);
        save(); translate(ox, oy); scale(k, k);
        if (!lit) plain();
        fontFace("michroma");
        const Color print(250, 244, 236), grey(176, 172, 168), teal(206, 255, 246), warm(255, 120, 84);
        char b[16];

        // serigrafia no vidro
        fillColor(Color(226, 222, 216)); textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        fontSize(12.5f); textLetterSpacing(1.6f); text(47, 17, "PORTADORA", nullptr);
        fillColor(grey); fontSize(8.f); textLetterSpacing(0.5f); if (hover >= 0) fillColor(Color(206, 255, 246)); text(178, 17.5f, hover < 0 ? "Limiter estéreo" : kNames[hover], nullptr);
        fillColor(grey);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        text(384, 17.5f, "Pico de saída", nullptr);
        text(513, 36, "Thresh", nullptr); text(561, 36, "Gain", nullptr); text(610, 36, "THD+IMD", nullptr);
        text(716, 17.5f, "Redução de ganho dB", nullptr); text(888, 17.5f, "THD + IMD %", nullptr);

        // letras acesas: escalas entre as barras
        static const struct { int seg; const char* t; } lev[] = {{0, "-40"}, {8, "-30"}, {18, "-20"}, {26, "-15"}, {35, "-10"}, {42, "-7"}, {48, "-5"}, {54, "-3"}, {60, "-1"}, {64, "0"}};
        for (const auto& m : lev) glow(48.f + 6 * m.seg + (m.seg == 0 ? 9 : m.seg == 64 ? -4 : 0), 60, 9.f, m.t, m.seg >= 54 ? warm : teal);
        for (int d : {0, 3, 6, 10, 20, 30}) { std::snprintf(b, sizeof b, d ? "-%d" : "0", d); glow(782.f - 6 * redAt((float)d) + (d == 0 ? -4 : d == 30 ? 4 : 0), 60, 9.f, b, warm); }
        glow(488.5f, 60, 10.f, "-", teal); glow(640, 41, 9.f, "+", warm); glow(640, 78, 9.f, "-", warm);
        static const struct { float seg; const char* t; } pct[] = {{0, "0.1"}, {8.9f, "1"}, {13.1f, "3"}, {17.8f, "10"}, {22, "30"}};
        for (const auto& m : pct) glow(822.f + 6 * m.seg + (m.seg == 0 ? 8 : m.seg == 22 ? -6 : 0), 60, 9.f, m.t, m.seg > 17 ? warm : teal);
        glow(811, 41, 9.f, "L", teal); glow(811, 78, 9.f, "R", teal);
        fontBlur(0); fontSize(8.f); textLetterSpacing(0.3f); fillColor(Color(6, 22, 20)); text(460, 42.5f, "LEFT", nullptr); text(460, 78.5f, "RIGHT", nullptr);
        { const float on = std::min(1.f, st.peak); fillColor(Color(1.f - 0.80f * on, 0.50f - 0.48f * on, 0.38f - 0.38f * on)); text(460, 60.5f, "LIMIT", nullptr); }

        // serigrafia no metal, com os colchetes do deck
        fillColor(print);
        fontSize(10.f); textLetterSpacing(0.5f); textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        text(507, 230, "Saturação", nullptr); { Color c = print; if (sat <= 0) c.alpha = 0.45f; fillColor(c); } text(746, 230, "Harmônicos ímpares", nullptr);
        textAlign(ALIGN_RIGHT | ALIGN_MIDDLE);
        std::snprintf(b, sizeof b, "%d%%", (int)std::lround(bite)); text(953, 230, b, nullptr);
        if (sat > 0) std::snprintf(b, sizeof b, "%d%%", std::max(1, (int)std::lround(sat))); else std::snprintf(b, sizeof b, "Off");
        fillColor(print); text(714, 230, b, nullptr);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE); fontSize(10.f); textLetterSpacing(0.2f);
        const Color abuse(255, 84, 56);
        for (int r = 0; r < 2; ++r) { // r = 0: Threshold, 0 a direita; r = 1: Gain, 0 a esquerda
            const float y = r ? FY : TY;
            fillColor(print); fontSize(10.f); textLetterSpacing(0.3f); textAlign(ALIGN_LEFT | ALIGN_MIDDLE); text(26, y, r ? "Gain" : "Threshold", nullptr);
            textAlign(ALIGN_CENTER | ALIGN_MIDDLE); fontSize(9.f);
            for (int d = 0; d <= 24; ++d) {
                const float x = xOf(r ? (float)d : (float)(24 - d)); const bool major = d % 3 == 0, hot = d > ABUSE;
                Color c = hot ? abuse : print; if (!major) c.alpha = 0.6f; fillColor(c);
                beginPath(); rect(x - 0.6f, y - (major ? 22 : 19), 1.2f, major ? 6 : 3); fill();
                if (major) { std::snprintf(b, sizeof b, r || !d ? "%d" : "-%d", d); text(x, y - 31, b, nullptr); }
            }
            fillColor(abuse); beginPath(); rect(r ? xOf(ABUSE) : FX0, y - 23.5f, FX1 - xOf(ABUSE), 1.4f); fill(); // faixa vermelha do abuso
        }
        if (thresh < -0.05f) { // seta: ganho que devolve exatamente o que o threshold abriu
            const float x = xOf(-thresh); fillColor(Color(150, 240, 60)); beginPath(); moveTo(x, FY + 13); lineTo(x - 4, FY + 19); lineTo(x + 4, FY + 19); closePath(); fill();
        }
        for (float x0 : {SX, BX}) for (int i = 0; i <= 10; ++i) { beginPath(); rect(x0 + SW * i / 10 - 0.5f, SY + 17, 1, i % 5 ? 3.5f : 6.f); fillColor(Color(250, 244, 236, i % 5 ? 0.55f : 0.95f)); fill(); }
        symbols();
        restore();
    }
    bool onMouse(const MouseEvent& e) override {
        if (e.button != 1) return false;
        if (!e.press) { if (satDrag) { satDrag = false; editParameter(kSat, false); return true; } if (biteDrag) { biteDrag = false; editParameter(kBite, false); return true; } if (!drag) return false; drag = false; editParameter(dragT ? kThreshold : kDrive, false); return true; }
        const float k = scaleNow(), x = ((float)e.pos.getX() - (getWidth() - W * k) / 2) / k, y = ((float)e.pos.getY() - (getHeight() - H * k) / 2) / k;
        if (y >= 0 && y < 112) { for (int& h : hold) h = 0; awake = 0; return true; } // clique no display zera os maximos
        if (std::fabs(y - AY) < AH + 5 && std::fabs(x - AX - 1.5f * AP) < 2 * AP) { choose(kAlgo, algo, (float)std::max(0, std::min(3, (int)std::lround((x - AX) / AP)))); return true; }
        if (std::fabs(y - KY) < KH + 5) {
            if (hit(x, K1L) || hit(x, K1R)) { choose(kMode, mode, x > (K1L + K1R) / 2 ? 1.f : 0.f); return true; }
            if (std::fabs(x - (K2L + K2R) / 2) < 2 * KW + 6) { choose(kSatType, satType, x > (K2L + K2R) / 2 ? 1.f : 0.f); return true; }
            if (std::fabs(x - K3) < K3W + 5) { choose(kIron, iron, iron > 0.5f ? 0.f : 1.f); return true; }
            if (std::fabs(x - K4) < K3W + 5) { choose(kBypass, bypass, bypass > 0.5f ? 0.f : 1.f); return true; }
        }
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
        const bool onT = std::fabs(y - TY) < 28, onG = !onT && std::fabs(y - FY) < 30;
        if (x < FX0 - 16 || x > FX1 + 16 || !(onT || onG)) return false;
        dragT = onT; const float now = onT ? MAXDB + thresh : drive, rest = onT ? MAXDB : 0;
        const bool dbl = e.time - lastClick < 300 && lastT == onT; lastClick = e.time; lastT = onT;
        editParameter(onT ? kThreshold : kDrive, true); drag = true;
        if (dbl) setMain(rest); else if (std::fabs(x - xOf(now)) > 12) setMain((x - FX0) / (FX1 - FX0) * MAXDB);
        lastX = (float)e.pos.getX(); raw = dragT ? MAXDB + thresh : drive; return true;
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
        if (!drag) {
            const float k = scaleNow(), x = ((float)e.pos.getX() - (getWidth() - W * k) / 2) / k, y = ((float)e.pos.getY() - (getHeight() - H * k) / 2) / k;
            static const float at[] = {K1L, K1R, K2L, K2R, K3, K4}; int now = -1;
            if (std::fabs(y - KY) < KH + 3) for (int i = 0; i < 6; ++i) if (std::fabs(x - at[i]) <= (i < 4 ? KW : K3W) + 0.5f) now = i;
            if (std::fabs(y - AY) < AH + 4) for (int i = 0; i < 4; ++i) if (std::fabs(x - AX - AP * i) <= AW) now = 6 + i;
            if (now != hover) { hover = now; awake = 0; }
            return false;
        }
        const float dx = (float)e.pos.getX() - lastX; lastX = (float)e.pos.getX();
        raw += dx / scaleNow() / (FX1 - FX0) * MAXDB * ((e.mod & kModifierShift) ? 0.1f : 1.0f);
        setMain(raw); return true;
    }
    bool onScroll(const ScrollEvent& e) override {
        const float k = scaleNow(), x = ((float)e.pos.getX() - (getWidth() - W * k) / 2) / k, y = ((float)e.pos.getY() - (getHeight() - H * k) / 2) / k;
        if (x > BX - 14 && std::fabs(y - BY) < 30) { editParameter(kBite, true); setBite(bite + (float)e.delta.getY() * ((e.mod & kModifierShift) ? 1.f : 5.f)); editParameter(kBite, false); return true; }
        if (x > SX - 14 && x < BX - 14 && std::fabs(y - SY) < 30) { editParameter(kSat, true); setSat(sat + (float)e.delta.getY() * ((e.mod & kModifierShift) ? 1.f : 5.f)); editParameter(kSat, false); return true; }
        if (x < 482 && std::fabs(y - TY) < 32) { editParameter(kThreshold, true); setThresh(thresh + (float)e.delta.getY() * ((e.mod & kModifierShift) ? 0.1f : 0.5f)); editParameter(kThreshold, false); return true; }
        if (x > 482 || y < 112) return false;
        editParameter(kDrive, true); set(drive + (float)e.delta.getY() * ((e.mod & kModifierShift) ? 0.1f : 0.5f)); editParameter(kDrive, false); return true;
    }
private:
    using Clock = std::chrono::steady_clock;

    // Fosforo: acende quase na hora e apaga aos poucos. A cauda e curta, para cada batida aparecer definida.
    static void phosphor(float& v, float target, float dt) { v += (target - v) * (1 - std::exp(-dt / (target > v ? 0.004f : 0.028f))); if (v < 0.002f) v = 0; }

    void step(float dt) {
        static const float db[] = {-40, -30, -20, -15, -10, -7, -5, -3, -1, 0}, at[] = {0, 8, 18, 26, 35, 42, 48, 54, 60, 64};
        for (int c = 0; c < 2; ++c) {
            const float v = out[c] + 1.0f; // 0 = teto de -1 dBTP
            float n = 0;
            for (int i = 1; i < 10; ++i) if (v >= db[i - 1]) n = at[i - 1] + (at[i] - at[i - 1]) * std::min(1.f, (v - db[i - 1]) / (db[i] - db[i - 1]));
            const int lit = (int)(n + 0.35f);
            hold[c] = std::max(hold[c], lit); // o maximo fica ate clicar no display
            for (int i = 0; i < SEGS; ++i) phosphor(st.seg[c][i], i < lit ? 1.f + 0.35f * i / SEGS : (i == hold[c] - 1 ? 1.7f : 0.f), dt);
            const int r = std::min(22, (int)(redAt(red[c]) + 0.5f)); hold[4 + c] = std::max(hold[4 + c], r);
            for (int i = 0; i < SEGS; ++i) if (i < 22) phosphor(st.seg[2 + c][21 - i], i < r ? 1.f : (i == hold[4 + c] - 1 ? 1.7f : 0.f), dt); // zero a direita, desce para a esquerda
        }
        for (int c = 0; c < 2; ++c) { // saturacao criada, por canal: escala logaritmica de 0,1% a 30%
            const int lit = made[c] > 0.1f ? std::min(22, (int)(8.88f * std::log10(made[c] / 0.1f) + 0.5f)) : 0; int& h = hold[2 + c]; h = std::max(h, lit);
            for (int i = 0; i < 22; ++i) phosphor(st.seg[4 + c][i], i < lit ? 1.f : (i == h - 1 ? 1.7f : 0.f), dt);
        }
        phosphor(st.type, satType, dt); phosphor(st.satOn, sat > 0 ? 1.f : 0.f, dt);
        phosphor(st.peak, peaks > 0.3f ? std::min(1.6f, 0.7f + peaks * 0.25f) : 0.f, dt);
        phosphor(st.asym, mode, dt); phosphor(st.iron, iron, dt); phosphor(st.bypass, bypass, dt);
        for (int i = 0; i < 4; ++i) phosphor(st.algo[i], (int)(algo + 0.5f) == i ? 1.f : 0.f, dt);
        static const int num[10] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
        shown += (std::min(99.9f, std::max(made[0], made[1])) - shown) * (1 - std::exp(-dt / 0.25f)); // numero mais calmo que a barra
        for (int m = 0; m < 3; ++m) {
            const int t = (int)std::lround((m == 0 ? -thresh : m == 1 ? drive : shown) * 10), dig[3] = {t / 100 % 10, t / 10 % 10, t % 10};
            for (int d = 0; d < 3; ++d) for (int s = 0; s < 7; ++s) phosphor(st.digit[m * 21 + d * 7 + s], num[dig[d]] >> s & 1 ? 1.f : 0.f, dt);
        }
        st.time = std::fmod(st.time + dt, 61.f);
    }
    // Escala da reducao: aberta ate 10 dB, onde se trabalha, e comprimida dali ate 30 dB.
    static float redAt(float v) {
        static const float db[] = {0, 3, 6, 10, 20, 30}, at[] = {0, 5, 9, 12, 17, 22};
        for (int i = 1; i < 6; ++i) if (v <= db[i]) return at[i - 1] + (at[i] - at[i - 1]) * (v - db[i - 1]) / (db[i] - db[i - 1]);
        return 22;
    }
    void glow(float x, float y, float size, const char* t, Color c, float a = 1) {
        fontSize(size); textLetterSpacing(0.5f);
        c.alpha = 0.55f * a; fillColor(c); fontBlur(5); text(x, y, t, nullptr);
        c.alpha = 0.95f * a; fillColor(c); fontBlur(0); text(x, y, t, nullptr);
    }
    // Sem shader (driver antigo): mesmo painel, sem luz.
    void plain() {
        const auto bar = [this](float x, float y, float w, float h, Color c) { beginPath(); rect(x - w / 2, y - h / 2, w, h); fillColor(c); fill(); };
        const Color black(16, 15, 16), dark(204, 198, 192), lit(150, 240, 60), white(250, 244, 236);
        bar(W / 2, H / 2, W, H, Color(152, 126, 108)); bar(W / 2, 56, W, 112, black);
        for (int r = 0; r < GlPanel::kRows; ++r) for (int i = 0; i < GlPanel::count(r); ++i) {
            const float a = 0.15f + 0.85f * std::min(1.f, st.seg[r][i]);
            beginPath(); rect(GlPanel::rowX[r * 3] + GlPanel::kPitch * i, GlPanel::rowY[r], GlPanel::kLit, GlPanel::rowH[r]);
            fillColor(GlPanel::isRed(r, i) ? Color(1.f, 0.35f, 0.2f, a) : Color(0.75f, 1.f, 0.95f, a)); fill();
        }
        for (int i = 0; i < 3; ++i) bar(460, 42 + 18 * i, 40, 13, i == 1 ? Color(170, 50, 30) : Color(170, 215, 208));
        char b[16]; fontFace("michroma"); textAlign(ALIGN_CENTER | ALIGN_MIDDLE); fontSize(14); fillColor(Color(206, 255, 246));
        std::snprintf(b, sizeof b, "%.1f", -thresh); text(513, 60, b, nullptr); std::snprintf(b, sizeof b, "%.1f", drive); text(561, 60, b, nullptr); std::snprintf(b, sizeof b, "%.1f", shown); text(610, 60, b, nullptr);
        bar(240, 201, 448, 138, Color(28, 27, 28)); 
        for (int r = 0; r < 2; ++r) { const float y = r ? FY : TY, at = r ? xOf(drive) : xOf(MAXDB + thresh), z = r ? FX0 : FX1; bar(272, y, 360, 9, black); bar((z + at) / 2, y, std::fabs(at - z), 4, lit); bar(at, y, 24, 23, Color(150, 145, 138)); bar(at, y, 2, 18, lit); }
        const auto keyAt = [&](float x, float hw, bool on) { bar(x, KY, 2 * hw + 8, 2 * KH + 8, black); bar(x, KY, 2 * hw, 2 * KH, on ? (x == K4 ? Color(255, 84, 56) : lit) : dark); };
        keyAt(K1L, KW, mode < 0.5f); keyAt(K1R, KW, mode > 0.5f); keyAt(K2L, KW, satType < 0.5f); keyAt(K2R, KW, satType > 0.5f); keyAt(K3, K3W, iron > 0.5f); keyAt(K4, K3W, bypass > 0.5f);
        bar(730, AY, 438, 2 * AH + 10, black); for (int i = 0; i < 4; ++i) bar(AX + AP * i, AY, 2 * AW, 2 * AH, (int)(algo + 0.5f) == i ? lit : dark);
        for (int i = 0; i < 2; ++i) { const float x0 = i ? BX : SX, v = (i ? bite : sat) * 0.01f; bar(x0 + SW / 2, SY, SW + 20, 9, black); bar(x0 + SW * v / 2, SY, SW * v, 4, lit); bar(x0 + SW * v, SY, 24, 23, Color(150, 145, 138)); bar(x0 + SW * v, SY, 2, 18, lit); }
    }
    float scaleNow() const { return std::min(getWidth() / W, getHeight() / H); }
    static float xOf(float d) { return FX0 + d / MAXDB * (FX1 - FX0); }
    static bool hit(float x, float at) { return std::fabs(x - at) < KW + 3; }
    void choose(uint32_t id, float& now, float v) { if (v == now) return; editParameter(id, true); now = v; setParameterValue(id, v); editParameter(id, false); awake = 0; }
    // Textos e simbolos das teclas, em volta do centro de cada uma.
    void symbols() {
        const auto pen = [this](float w, float a = 1.f) { strokeColor(Color(26, 28, 23, a)); strokeWidth(w); };
        const auto line = [this](float x0, float y0, float x1, float y1) { beginPath(); moveTo(x0, y0); lineTo(x1, y1); stroke(); };
        lineCap(ROUND); lineJoin(ROUND);
        fontSize(9.f); textLetterSpacing(0.2f); textAlign(ALIGN_CENTER | ALIGN_MIDDLE); fillColor(Color(26, 28, 23));
        text(K1L, KY + 0.5f, "Simétrico", nullptr); text(K1R, KY + 0.5f, "Assimétrico", nullptr); text(K4, KY + 0.5f, "Bypass", nullptr);
        static const char* const algos[4] = {"Clínico", "Adaptativo", "Rádio", "Vintage"};
        for (int i = 0; i < 4; ++i) text(AX + AP * i, AY + 0.5f, algos[i], nullptr);
        // Saturacao normal: a 6J7 (1620) do preamp, um pentodo de aquecimento indireto. Multibanda: faixas lado a lado.
        {
            const float x = K2L, y = KY;
            pen(1.5f); beginPath(); circle(x, y, 19.5f); stroke();
            pen(2.4f); line(x - 8, y - 11, x + 8, y - 11); pen(1.5f); line(x, y - 11, x, y - 23.5f);       // placa
            for (int g = 0; g < 3; ++g) {                                                             // supressora, blindagem, controle
                const float gy = y - 5.5f + 5.f * g; for (int d = -1; d <= 1; ++d) line(x - 1.8f + 7.f * d, gy, x + 1.8f + 7.f * d, gy);
                if (g == 1) line(x + 12.5f, gy, x + 25, gy); else line(x - 12.5f, gy, x - 25, gy);
            }
            pen(1.8f); beginPath(); moveTo(x - 7.5f, y + 23); lineTo(x - 7.5f, y + 9.5f); lineTo(x + 7.5f, y + 9.5f); lineTo(x + 7.5f, y + 12); stroke(); // catodo
            pen(1.2f); beginPath(); moveTo(x - 3, y + 22.5f); lineTo(x - 3, y + 16); lineTo(x, y + 13); lineTo(x + 3, y + 16); lineTo(x + 3, y + 22.5f); stroke(); // filamento
        }
        pen(1.8f);
        for (int b = 0; b < 3; ++b) { const float x = K2R - 12 + 12.f * b; beginPath(); moveTo(x - 9, KY + 11); bezierTo(x - 5, KY + 11, x - 6, KY - 11, x, KY - 11); bezierTo(x + 6, KY - 11, x + 5, KY + 11, x + 9, KY + 11); stroke(); }
        // Transformador: simbolo de esquema, duas bobinas e o nucleo.
        pen(1.8f); line(K3 - 2, KY - 14, K3 - 2, KY + 14); line(K3 + 2, KY - 14, K3 + 2, KY + 14);
        for (int s = -1; s <= 1; s += 2) {
            const float x = K3 + 8.f * s; beginPath(); moveTo(x + 7 * s, KY - 12); lineTo(x, KY - 12);
            for (int i = 0; i < 3; ++i) { const float y = KY - 12 + 8.f * i; bezierTo(x - 6.f * s, y, x - 6.f * s, y + 8, x, y + 8); }
            lineTo(x + 7 * s, KY + 12); stroke();
        }
    }
    void bracket(float x0, float x1, float mid, float gap, float y, float drop) {
        fillColor(Color(250, 244, 236, 0.85f)); beginPath();
        rect(x0, y - 0.5f, mid - gap - x0, 1); rect(mid + gap, y - 0.5f, x1 - mid - gap, 1); rect(x0, y - 0.5f, 1, drop); rect(x1 - 1, y - 0.5f, 1, drop); fill();
    }
    void set(float v) { v = std::max(0.f, std::min(MAXDB, v)); if (v == drive) return; drive = v; awake = 0; setParameterValue(kDrive, v); }

    void setThresh(float v) { v = std::max(-MAXDB, std::min(0.f, v)); if (v == thresh) return; thresh = v; awake = 0; setParameterValue(kThreshold, v); }
    void setMain(float v) { if (dragT) setThresh(v - MAXDB); else set(v); }
    void setSat(float v) { v = std::max(0.f, std::min(100.f, v)); if (v == sat) return; sat = v; awake = 0; setParameterValue(kSat, v); }

    void setBite(float v) { v = std::max(0.f, std::min(100.f, v)); if (v == bite) return; bite = v; awake = 0; setParameterValue(kBite, v); }

    GlPanel gl; GlPanel::State st;
    float drive = 0, thresh = 0, bypass = 0, algo = 0, mode = 0, sat = 0, satType = 1, bite = 0, iron = 0, rawBite = 0, rawSat = 0, lastX = 0, peaks = 0, out[2] = {-60, -60}, red[2] = {0, 0};
    static constexpr const char* kNames[10] = {"Limiter simétrico", "Limiter assimétrico", "Saturação normal", "Saturação multibanda", "Transformador", "Bypass", "Clínico: o mais neutro", "Adaptativo: evita o tremor", "Rádio: volume firme", "Vintage: preserva o ataque"};
    int hover = -1, hold[6] = {}; float made[2] = {0, 0}, shown = 0, awake = 0;
    float raw = 0; uint lastClick = 0; uint lastSat = 0, lastBite = 0; bool drag = false, dragT = false, lastT = false, satDrag = false, biteDrag = false; Clock::time_point last;
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PortadoraUI)
};
UI* createUI() { return new PortadoraUI(); }
END_NAMESPACE_DISTRHO
