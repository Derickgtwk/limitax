// Saturacao em 8x, antes do limiter. Em 0 o sinal passa intacto, apenas atrasado.
#pragma once
#include "RadioLimiter.hpp"
#include "ColorEngine.hpp"

namespace radiolim {

constexpr int kSatOS = 8; // o extremo do curso cria harmonicos demais para 4x

enum Kind { kRca = 0, kBeyond = 1 };

class Saturator {
public:
    ColorEngine color;
    void prepare(double sampleRate) {
        sr = sampleRate; os.prepare(sr); aSmooth = onePole(20.0, sr); aMatch = onePole(3000.0, sr); aMatchHp = 1 - std::exp(-2 * kPi * 120 / sr);
        for (auto& c : ch) {
            c.dry.prepare(kPhaseTaps); c.up.prepare(kPhaseTaps + 1); c.down.prepare(kSatOS * kPhaseTaps + 1);
            c.flush = 0; c.fresh.prepare(sr);
        }
        color.prepare(sr * kSatOS, sr); kind = kindTarget;
        amount = target; mix = target > 0 ? 1.0 : 0.0; running = false;
    }
    static constexpr int latency() { return kPhaseTaps; }
    void setAmount(double a) { target = std::clamp(a, 0.0, 1.0); }

    void setBite(double b) { biteTarget = std::clamp(b, 0.0, 1.0); } // 0 = JFET, 1 = valvula; no Alem, quanto o ataque morde
    double freshPower(int c) const { return running ? ch[c].fresh.power() : 0.0; }
    void setKind(int k) { kindTarget = std::clamp(k, 0, 1); }

    // in e out podem ser o mesmo buffer
    void process(const float* const* in, float* const* out, int n) {
        for (int i = 0; i < n; ++i) {
            const double mixTo = target > 0 && kind == kindTarget ? 1.0 : 0.0; // trocar de tipo passa pelo som limpo
            mix += aSmooth * (mixTo - mix); if (std::fabs(mix - mixTo) < 1e-5) mix = mixTo;
            if (target > 0) { amount += aSmooth * (target - amount); if (std::fabs(amount - target) < 1e-6) amount = target; }
            if (mix == 0) kind = kindTarget;
            const bool on = mix > 0;
            if (on && !running) { for (auto& c : ch) c.fresh.reset(); color.reset(); lastAmount = -1; amount = target; bite = biteTarget; color.setBite(bite); colorGain = std::pow(10.0, makeupDb(kind, amount, bite) / 20.0); match.start(colorGain); }
            running = on;
            if (on && bite != biteTarget) { bite += aSmooth * (biteTarget - bite); if (std::fabs(bite - biteTarget) < 1e-6) bite = biteTarget; color.setBite(bite); lastAmount = -1; }
            if (on && amount != lastAmount) update();
            if (on && kind == kBeyond) color.control();
            const double gainNow = colorGain;
            for (int c = 0; c < 2; ++c) {
                // fora de +18 dBFS nao e musica: o limite so protege o modelo contra valores absurdos
                const double v = in[c][i], x = std::isfinite(v) ? std::clamp(v, -8.0, 8.0) : 0.0;
                out[c][i] = tick(ch[c], c, v, x, on, gainNow);
            }
        }
    }

private:
    struct Channel {
        Delay dry; History up, down; NewSound fresh; int flush = 0;
    };
    void update() {
        color.setAmount(amount); lastAmount = amount;
    }
    // Compara o volume antes e depois da saturacao (graves descontados, media de 3 s) e iguala.
    struct Match {
        double hi[2] = {}, ho[2] = {}, ei = 1, eo = 1;
        void start(double makeup) { *this = Match(); ei = 1e-4; eo = ei / (makeup * makeup); }
        double run(int c, double in, double out, double aHp, double aE) {
            hi[c] += aHp * (in - hi[c]); ho[c] += aHp * (out - ho[c]); const double x = in - hi[c], y = out - ho[c];
            ei += aE * (x * x - ei); eo += aE * (y * y - eo); return std::clamp(std::sqrt((ei + 1e-9) / (eo + 1e-9)), 0.5, 2.0);
        }
    } match;
    // Ponto de partida da compensacao: media em musica com pico em 0 e em -6 dBFS.
    static double makeupDb(int kind, double a, double bite) {
        const double h = std::max(0.0, 2 * a - 1); return kind == kRca ? (0.45 + 0.95 * bite) * h * h : 0;
    }
    float tick(Channel& c, int n, double raw, double x, bool on, double gain) {
        const double dry = c.dry.push(raw);
        c.up.push(x);
        if (on) c.flush = kSatOS * kPhaseTaps + 8;
        if (c.flush == 0) return (float)dry;
        --c.flush;
        // So a diferenca entre saturado e limpo passa pelo filtro de volta: o sinal limpo nao e filtrado.
        double r = 0;
        for (int ph = 0; ph < kSatOS; ++ph) {
            double d = 0;
            if (on) {
                const double u = dot(os.up[ph].data(), c.up.data(), kPhaseTaps + 1);
                const double y = u + (kind == kRca ? color.rca(n, u) : color.beyond(n, u));
                if (ph == 0) { colorGain = match.run(n, u, y, aMatchHp, aMatch); c.fresh.push(kind == kRca ? color.clean[n] : u, y); }
                d = mix * (gain * y - u);
            }
            c.down.push(d);
            if (ph == 0) r = dot(os.down.data(), c.down.data(), kSatOS * kPhaseTaps + 1);
        }
        return (float)(dry + r);
    }
    double sr = 48000, aSmooth = 0, aMatch = 0, aMatchHp = 0, amount = 0, lastAmount = -1, target = 0, mix = 0, bite = 0, biteTarget = 0, colorGain = 1; int kind = kBeyond, kindTarget = kBeyond; bool running = false;
    OsCoefsT<kSatOS> os; Channel ch[2];
};

// Transformador de entrada, saturador, limiter (com o transformador de saida dentro): a ordem do plugin.
class Portadora {
public:
    double meterSat[2] = {0, 0}; // % do som criado pela saturacao e pelos transformadores, por canal, maximo desde a ultima leitura
    Saturator sat; RadioLimiter lim; NewSound fresh[2]; IronTone tone[2]; IronCore ironIn[2];
    IronCore::Params ironInParams = {60, 1.0, 1.2, 0.0}; // transformador de entrada, sem DC
    void prepare(double sr) { sat.prepare(sr); lim.prepare(sr); for (auto& t : tone) t.prepare(sr); for (auto& i : ironIn) i.prepare(ironInParams, sr); for (auto& f : fresh) f.prepare(sr); toneMix = toneTarget; aTone = onePole(30.0, sr); byMix = byTarget; byStep = 1 / (0.010 * sr); for (auto& d : dry) d.assign(latency() + 1, 0.f); at = 0; }
    // Bypass: o sinal original, atrasado o mesmo que o processado, com troca gradual de 10 ms. A cadeia continua rodando.
    void setBypass(bool on) { byTarget = on ? 1 : 0; }
    void setIron(bool on, bool clean) { toneTarget = on ? 1.0 : 0.0; lim.setIron(on, clean); for (auto& i : ironIn) i.setClean(clean); }
    int latency() const { return sat.latency() + lim.latency(); }
    void process(const float* const* in, float* const* out, int n) {
#if defined(__SSE2__) || defined(_M_X64)
        const unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040);
#endif
        for (int i = 0; i < n; i += kChunk) {
            const int m = std::min(kChunk, n - i);
            const float* a[2] = {in[0] + i, in[1] + i}; float* b[2] = {buf[0], buf[1]}; float* o[2] = {out[0] + i, out[1] + i};
            for (int c = 0; c < 2; ++c) std::copy_n(a[c], m, raw[c]); // antes de tudo: entrada e saida podem ser o mesmo buffer
            // Transformador de entrada e resposta dos dois, antes de tudo: os picos ja entram na conta do limiter.
            for (int k = 0; k < m && (toneMix > 0 || toneTarget > 0); ++k) {
                if (toneMix == 0) { for (auto& t : tone) t.reset(); for (auto& q : ironIn) q.reset(); for (auto& f : fresh) f.reset(); }
                toneMix += aTone * (toneTarget - toneMix); if (std::fabs(toneMix - toneTarget) < 1e-5) toneMix = toneTarget;
                for (int c = 0; c < 2; ++c) {
                    const double v = std::isfinite(a[c][k]) ? std::clamp((double)a[c][k], -8.0, 8.0) : 0.0;
                    const double add = ironIn[c].harmonics(v); fresh[c].push(v, v + toneMix * add);
                    pre[c][k] = (float)(v + toneMix * (tone[c].process(v + add) - v));
                }
                if (k == m - 1) { a[0] = pre[0]; a[1] = pre[1]; }
            }
            sat.process(a, b, m);
            const float* s[2] = {buf[0], buf[1]}; lim.process(s, o, m);
            for (int k = 0; k < m; ++k) {
                byMix = byTarget > byMix ? std::min(byTarget, byMix + byStep) : std::max(byTarget, byMix - byStep);
                const size_t next = at + 1 == dry[0].size() ? 0 : at + 1;
                for (int c = 0; c < 2; ++c) {
                    dry[c][at] = std::isfinite(raw[c][k]) ? raw[c][k] : 0.f; const float d = dry[c][next];
                    if (byMix >= 1) o[c][k] = d; else if (byMix > 0) o[c][k] = (float)(o[c][k] + byMix * (d - o[c][k]));
                }
                at = next;
            }
            for (int c = 0; c < 2; ++c) meterSat[c] = std::max(meterSat[c], 100 * std::sqrt((toneMix > 0 ? fresh[c].power() : 0.0) + sat.freshPower(c) + lim.freshPower(c)));
        }
#if defined(__SSE2__) || defined(_M_X64)
        _mm_setcsr(csr);
#endif
    }
private:
    static constexpr int kChunk = 64;
    float buf[2][kChunk], pre[2][kChunk], raw[2][kChunk]; std::vector<float> dry[2]; size_t at = 0; double byMix = 0, byTarget = 0, byStep = 1; double toneMix = 0, toneTarget = 0, aTone = 0;
};
} // namespace radiolim
