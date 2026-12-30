// Limiter de radio em banda larga: um unico ganho, release dependente do programa e da frequencia.
// Sem alocacao, lock ou log em process().
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#if defined(__SSE2__) || defined(_M_X64)
#include <immintrin.h>
#endif

namespace radiolim {

constexpr double kPi = 3.14159265358979323846;
constexpr int kBands = 4;

struct Params {
    double ceiling_dbtp = -1.0;
    // Faixas usadas SO para medir o que causou o pico. O audio nunca e dividido.
    double split_hz[3] = {120.0, 500.0, 3000.0};
    double attack_ms[kBands] = {8.0, 3.0, 1.5, 0.7};
    double hold_ms[kBands] = {25.0, 10.0, 4.0, 2.0};
    double release_ms[kBands] = {220.0, 130.0, 70.0, 35.0};
    double clip_budget_db = 3.0;       // quanto um transiente pode passar para o clipper
    double platform_charge_ms = 400.0; // reducao sustentada vira "plataforma"
    double platform_release_ms = 1500.0;
    double platform_hold_ms = 25.0;
    double look1_ms = 2.0;
    double cancel_hz = 2000.0, cancel_delay_ms = 1.0;
    double look3_ms = 1.5, hold3_ms = 10.0;
    // Modo assimetrico: largura da zona em que as duas metades conduzem juntas (1.0 = teto).
    double overlap = 0.2;
    double dc_hz = 4.0;
    double release3_low_ms = 150.0, release3_high_ms = 30.0;
};

inline double onePole(double ms, double sr) { return 1.0 - std::exp(-1.0 / (ms * 0.001 * sr)); }

inline std::vector<double> kaiserLowpass(int taps, double fc /*ciclos por amostra*/, double beta) {
    auto i0 = [](double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
    std::vector<double> h(taps);
    const double m = (taps - 1) * 0.5; double sum = 0;
    for (int i = 0; i < taps; ++i) {
        const double t = i - m, r = t / m;
        h[i] = (std::fabs(t) < 1e-12 ? 2 * fc : std::sin(2 * kPi * fc * t) / (kPi * t)) * i0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / i0(beta);
        sum += h[i];
    }
    for (auto& v : h) v /= sum;
    return h;
}

class Delay {
public:
    void prepare(int d) { b.assign(d + 1, 0.0); p = 0; }
    double push(double x) { b[p] = x; if (++p == b.size()) p = 0; return b[p]; }
private:
    std::vector<double> b; size_t p = 0;
};

// Historico espelhado: a janela e sempre contigua.
class History {
public:
    void prepare(int n_) { n = n_; b.assign(2 * n, 0.0); p = 0; }
    void push(double x) { p = (p == 0 ? n : p) - 1; b[p] = b[p + n] = x; }
    const double* data() const { return &b[p]; } // [0] = mais recente
private:
    std::vector<double> b; int n = 0, p = 0;
};

inline double dot(const double* a, const double* b, int n) {
    double s0 = 0, s1 = 0, s2 = 0, s3 = 0; int i = 0;
    for (; i + 3 < n; i += 4) { s0 += a[i] * b[i]; s1 += a[i + 1] * b[i + 1]; s2 += a[i + 2] * b[i + 2]; s3 += a[i + 3] * b[i + 3]; }
    for (; i < n; ++i) s0 += a[i] * b[i];
    return (s0 + s1) + (s2 + s3);
}

constexpr int kOS = 4, kPhaseTaps = 32; // atraso de cada sentido: 16 amostras na taxa base
struct OsCoefs {
    std::vector<double> up[kOS], down;
    void prepare(double sr) {
        const int taps = kOS * kPhaseTaps + 1; // impar: atraso inteiro
        // Subida: corte em Nyquist, para o detector de pico real enxergar toda a banda.
        // Descida: corta o residuo do clipper acima da faixa audivel, contra aliasing.
        auto h = kaiserLowpass(taps, 0.5 / kOS, 6.0);
        for (int ph = 0; ph < kOS; ++ph) {
            up[ph].assign(kPhaseTaps + 1, 0.0);
            double sum = 0;
            for (int i = 0; i * kOS + ph < taps; ++i) { up[ph][i] = h[i * kOS + ph]; sum += up[ph][i]; }
            for (auto& v : up[ph]) v /= sum; // ganho DC exato em todas as fases
        }
        down = kaiserLowpass(taps, std::min(0.47, 22500.0 / sr) / kOS, 7.0);
    }
};

// Suavizacao FIR (duas medias moveis) em ponto fixo: soma exata, sem deriva.
class Smoother {
public:
    void prepare(int latency) { const int a = latency / 2, c = latency - a; n1 = a + 1; n2 = c + 1; r1.assign(n1, 0); r2.assign(n2, 0); s1 = s2 = 0; p1 = p2 = 0; }
    double process(double x) {
        const int64_t v = (int64_t)std::ceil(x * kScale);
        s1 += v - r1[p1]; r1[p1] = v; if (++p1 == n1) p1 = 0;
        const int64_t m = (s1 + n1 - 1) / n1;
        s2 += m - r2[p2]; r2[p2] = m; if (++p2 == n2) p2 = 0;
        return (double)s2 / (kScale * n2);
    }
private:
    static constexpr double kScale = 1099511627776.0; // 2^40
    std::vector<int64_t> r1, r2; int64_t s1 = 0, s2 = 0; int n1 = 1, n2 = 1, p1 = 0, p2 = 0;
};

class SlidingMax {
public:
    void prepare(int window) { w = window; q.assign(window + 1, {0, 0.0}); head = size = 0; t = 0; }
    double process(double x) {
        const int cap = (int)q.size();
        if (size && q[head].first <= t - w) { head = (head + 1) % cap; --size; }
        while (size && q[(head + size - 1) % cap].second <= x) --size;
        q[(head + size) % cap] = {t, x}; ++size; ++t;
        return q[head].second;
    }
private:
    std::vector<std::pair<int64_t, double>> q; int w = 1, head = 0, size = 0; int64_t t = 0;
};

class RadioLimiter {
public:
    Params p;
    // medidores (dB, positivos = reducao), maximo desde a ultima leitura
    double meterHalf[2] = {0, 0}; // semiciclo positivo, negativo
    double meterGain = 0, meterClip = 0, meterSafety = 0;
    double traceGain = 0, traceSafety = 0; // instantaneo, para os testes

    void prepare(double sampleRate) {
        sr = sampleRate;
        ceil_ = std::pow(10.0, p.ceiling_dbtp / 20.0);
        for (int i = 0; i < 3; ++i) aSplit[i] = 1.0 - std::exp(-2 * kPi * p.split_hz[i] / sr);
        aEnergy = onePole(4.0, sr); aCancel = onePole(5.0, sr); aDrive = onePole(15.0, sr);
        for (int k = 0; k < kBands; ++k) {
            att[k] = onePole(p.attack_ms[k], sr); rel[k] = 1.0 - onePole(p.release_ms[k], sr);
            holdN[k] = (int)std::lround(p.hold_ms[k] * 0.001 * sr);
        }
        charge = onePole(p.platform_charge_ms, sr); relP = 1.0 - onePole(p.platform_release_ms, sr);
        holdPN = (int)std::lround(p.platform_hold_ms * 0.001 * sr);
        const int l1 = (int)std::lround(p.look1_ms * 0.001 * sr), dc = (int)std::lround(p.cancel_delay_ms * 0.001 * sr),
                  l3 = (int)std::lround(p.look3_ms * 0.001 * sr), half = kPhaseTaps / 2;
        os.prepare(sr);
        lp = kaiserLowpass(2 * dc + 1, p.cancel_hz / sr, 5.0);
        l3Rel[0] = std::log(p.release3_low_ms); l3Rel[1] = std::log(p.release3_high_ms);
        for (auto& c : ch) {
            c.d1.prepare(l1); c.dClip.prepare(2 * half + dc); c.d3.prepare(half + l3);
            c.hUp.prepare(kPhaseTaps + 1); c.hTp.prepare(kPhaseTaps + 1); c.hDown.prepare(kOS * kPhaseTaps + 1); c.hRes.prepare(2 * dc + 1);
            for (auto& m : c.max3) m.prepare(l3 + 1 + (int)std::lround(p.hold3_ms * 0.001 * sr));
            for (auto& m : c.smooth3) m.prepare(l3);
            c.hRaw.prepare(kPhaseTaps + 1); c.hShape.prepare(kOS * kPhaseTaps + 1); c.hShapeD.prepare(2 * dc + 1);
            c.gPos.prepare(kPhaseTaps + 1); c.gNeg.prepare(kPhaseTaps + 1); c.dc = c.shift3 = 0;
            for (int i = 0; i <= kPhaseTaps; ++i) { c.gPos.push(1.0); c.gNeg.push(1.0); } c.shape = 0;
            c.env3[0] = c.env3[1] = 0; c.active = c.resActive = c.tpHot = 0;
            for (auto& a : c.lpState) a[0] = a[1] = 0;
        }
        flushN = kOS * kPhaseTaps + 2 * dc + 8; dcN = dc;
        latencySamples = l1 + 2 * half + dc + half + l3;
        for (int k = 0; k < kBands; ++k) { e[k] = 0; w[k] = 0; }
        for (auto& h : half2) { h = Half(); h.smooth.prepare(l1); }
        aDc = 1.0 - std::exp(-2 * kPi * p.dc_hz / sr);
        bendNorm = 1.0 / (std::sqrt(1 + p.overlap * p.overlap) - p.overlap);
        aMode = onePole(30.0, sr); mode = modeTarget;
        cancel = 1; gainNow = -1;
        meterGain = meterClip = meterSafety = meterHalf[0] = meterHalf[1] = 0;
    }
    int latency() const { return latencySamples; }
    void setAsymmetric(bool on) { modeTarget = on ? 1.0 : 0.0; }
    void setDrive(double db) { driveTarget = std::pow(10.0, db / 20.0); }

    void process(const float* const* in, float* const* out, int n) {
#if defined(__SSE2__) || defined(_M_X64)
        const unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040);
#endif
        if (gainNow < 0) gainNow = driveTarget;
        const double inv = 1.0 / ceil_;
        for (int i = 0; i < n; ++i) {
            gainNow += aDrive * (driveTarget - gainNow);
            if (std::fabs(gainNow - driveTarget) < 1e-9) gainNow = driveTarget;
            double x[2];
            for (int c = 0; c < 2; ++c) { const double v = in[c][i]; x[c] = (std::isfinite(v) ? std::clamp(v, -1e3, 1e3) : 0.0) * gainNow * inv; }
            mode += aMode * (modeTarget - mode); if (std::fabs(mode - modeTarget) < 1e-6) mode = modeTarget;
            double g[2]; gainComputer(x, g);
            const double relTarget = std::exp(l3Rel[1] + (l3Rel[0] - l3Rel[1]) * std::min(1.0, w[0] + 0.5 * w[1]));
            const double rel3 = 1.0 - 1.0 / (relTarget * 0.001 * sr);
            cancel += aCancel * ((w[2] + w[3]) - cancel);
            traceSafety = 0;
            for (int c = 0; c < 2; ++c) out[c][i] = (float)output(ch[c], ch[c].d1.push(x[c]), g, rel3);
        }
#if defined(__SSE2__) || defined(_M_X64)
        _mm_setcsr(csr);
#endif
    }

private:
    struct Channel {
        double lpState[3][2];
        Delay d1, dClip, d3; History hUp, hTp, hDown, hRes, hRaw, hShape, hShapeD; SlidingMax max3[2]; Smoother smooth3[2];
        History gPos, gNeg;            // ganhos atrasados, alinhados com o sinal em 4x
        double dc = 0, shift3 = 0; int shape = 0;  // deslocamento DC estimado da parte par
        double env3[2] = {0, 0}; int active = 0, resActive = 0, tpHot = 0;
    };

    // Uma memoria de ganho completa por semiciclo. No modo simetrico as duas veem o mesmo
    // pico e dao o mesmo numero, e a parte assimetrica some por completo.
    struct Half { double s[kBands] = {0, 0, 0, 0}, P = 0; int hold[kBands] = {0, 0, 0, 0}, holdP = 0; Smoother smooth; };

    // Etapa 1: quanto reduzir (dB) e com que velocidade soltar, para cada semiciclo.
    void gainComputer(const double* x, double* g) {
        double inst[kBands] = {0, 0, 0, 0};
        for (int c = 0; c < 2; ++c) {
            double lows[3];
            for (int b = 0; b < 3; ++b) { auto& z = ch[c].lpState[b]; z[0] += aSplit[b] * (x[c] - z[0]); z[1] += aSplit[b] * (z[0] - z[1]); lows[b] = z[1]; }
            const double band[kBands] = {lows[0], lows[1] - lows[0], lows[2] - lows[1], x[c] - lows[2]};
            for (int k = 0; k < kBands; ++k) inst[k] += band[k] * band[k];
        }
        double sum = 1e-20;
        for (int k = 0; k < kBands; ++k) { e[k] += aEnergy * (inst[k] - e[k]); sum += e[k]; }
        for (int k = 0; k < kBands; ++k) w[k] = e[k] / sum;

        double pos = 0, neg = 0;
        for (int c = 0; c < 2; ++c) {
            // O DC retirado depois desloca a onda: cada lado ganha ou perde essa folga.
            const double o = std::clamp(ch[c].dc, -0.3, 0.3);
            pos = std::max(pos, x[c] / (1 + o)); neg = std::max(neg, -x[c] / (1 - o));
        }
        const double both = std::max(pos, neg);
        const double need[2] = {pos + (1 - mode) * (both - pos), neg + (1 - mode) * (both - neg)};
        traceGain = 0;
        double red[2] = {halfGain(half2[0], need[0]), halfGain(half2[1], need[1])};
        // Diferenca de ate 0,1 dB e ruido da medida: iguala, para um sinal simetrico ficar simetrico.
        const double floor_ = std::max(red[0], red[1]) - 0.1;
        for (int h = 0; h < 2; ++h) {
            const double d = std::max(red[0], red[1]) - red[h];
            red[h] = red[h] >= floor_ ? red[h] + d : red[h] + 0.1;
            meterHalf[h] = std::max(meterHalf[h], red[h] > 0.1 ? red[h] : 0.0);
            g[h] = std::pow(10.0, -half2[h].smooth.process(red[h]) / 20.0);
        }
        meterGain = std::max(meterGain, traceGain);
    }

    double halfGain(Half& h, double pk) {
        const double req = pk > 1.0 ? 20.0 * std::log10(pk) : 0.0;
        double total = h.P; for (double v : h.s) total += v;
        // So o que FALTA e distribuido entre as faixas: a soma nunca passa do necessario.
        const double miss = std::max(0.0, req - total), hard = std::max(0.0, miss - p.clip_budget_db), soft = miss - hard;
        const bool sustaining = req > 0 && req >= total - 0.1;
        if (sustaining) h.holdP = holdPN;
        for (int k = 0; k < kBands; ++k) {
            double& s = h.s[k];
            s += w[k] * (hard + soft * att[k]);
            if (sustaining && w[k] > 0.05) h.hold[k] = holdN[k];
            // enquanto o grave segura o pico, nenhuma faixa solta dentro do ciclo dele
            if (h.hold[k] > 0) --h.hold[k]; else if (!(h.holdP > 0 && w[0] > 0.5)) s *= rel[k];
            const double mv = s * charge; s -= mv; h.P += mv;
            if (s < 1e-7) s = 0;
        }
        if (h.holdP > 0) --h.holdP; else h.P *= relP;
        if (h.P < 1e-7) h.P = 0;
        total = h.P; for (double v : h.s) total += v;
        traceGain = std::max(traceGain, total);
        return total;
    }

    // Parte par do ganho duplo: y = media*x + bend(x). As duas metades conduzem juntas perto de
    // zero (bias de classe AB), entao a curva cruza o zero sem quina e com inclinacao = media.
    // A normalizacao faz o semiciclo mais reduzido chegar exatamente ao seu ganho no pico.
    double bend(double x, double gp, double gn) const {
        const double b = p.overlap / std::min(gp, gn); // relativa ao pico do lado mais reduzido
        return 0.5 * (gp - gn) * (std::sqrt(x * x + b * b) - b) * bendNorm;
    }

    double output(Channel& c, double x, const double* g, double rel3) {
        // Etapa 2, em 4x: assimetria + clipper. So os residuos passam pelos filtros de volta.
        const double u = x * 0.5 * (g[0] + g[1]);
        c.hUp.push(u); c.hRaw.push(x); c.gPos.push(g[0]); c.gNeg.push(g[1]);
        const double dry = c.dClip.push(u);
        if (std::fabs(x) > 0.5 || std::fabs(u) > 0.5) c.active = kPhaseTaps + 2;
        if (g[0] != g[1]) c.shape = flushN;
        const bool shaping = c.shape > 0;
        double r = 0, sh = 0, even = 0;
        if (c.active > 0 || c.resActive > 0 || shaping) {
            const int m = kPhaseTaps / 2;
            for (int ph = 0; ph < kOS; ++ph) {
                double o = 0, b = 0;
                const double v = (c.active > 0) ? dot(os.up[ph].data(), c.hUp.data(), kPhaseTaps + 1) : 0;
                if (shaping) {
                    const double t = ph / (double)kOS; // interpola os ganhos entre amostras
                    const double gp = c.gPos.data()[m] + t * (c.gPos.data()[m - 1] - c.gPos.data()[m]);
                    const double gn = c.gNeg.data()[m] + t * (c.gNeg.data()[m - 1] - c.gNeg.data()[m]);
                    b = bend(dot(os.up[ph].data(), c.hRaw.data(), kPhaseTaps + 1), gp, gn);
                    even += b * (1.0 / kOS);
                    c.hShape.push(b);
                    if (ph == 0) sh = dot(os.down.data(), c.hShape.data(), kOS * kPhaseTaps + 1);
                }
                if (c.active > 0) { const double z = v + b - (shaping ? c.dc : 0.0); o = z > 1 ? z - 1 : (z < -1 ? z + 1 : 0.0); }
                even -= o * (1 - cancel) * (1.0 / kOS); // o clip tambem desloca o DC
                if (o != 0) { c.resActive = flushN; meterClip = std::max(meterClip, 20 * std::log10(1 + std::fabs(o))); }
                c.hDown.push(o);
                if (ph == 0) r = dot(os.down.data(), c.hDown.data(), kOS * kPhaseTaps + 1);
            }
            if (c.active > 0) --c.active;
        }
        double y = dry;
        if (shaping || c.dc != 0) {
            // Tira o DC so da parte par; o resto do sinal nao passa por filtro nenhum.
            c.dc += aDc * (even + c.shift3 - c.dc); c.shift3 = 0; if (!shaping && std::fabs(c.dc) < 1e-7) c.dc = 0;
            c.hShapeD.push(sh - c.dc);
            y += c.hShapeD.data()[dcN];
            if (c.shape > 0) --c.shape;
        }
        if (c.resActive > 0) {
            c.hRes.push(r);
            // Cancelamento de distorcao: devolve os produtos abaixo de ~2 kHz quando o clip vem dos agudos.
            y += cancel * dot(lp.data(), c.hRes.data(), 2 * dcN + 1) - c.hRes.data()[dcN];
            --c.resActive;
        }
        // Etapa 3: seguranca de pico real com lookahead, tambem por semiciclo.
        c.hTp.push(y);
        double tp[2] = {std::max(0.0, y), std::max(0.0, -y)};
        if (std::fabs(y) > 0.4) c.tpHot = kPhaseTaps + 2;
        if (c.tpHot > 0) { --c.tpHot; for (int ph = 0; ph < kOS; ++ph) { const double v = dot(os.up[ph].data(), c.hTp.data(), kPhaseTaps + 1); tp[0] = std::max(tp[0], v); tp[1] = std::max(tp[1], -v); } }
        const double both = std::max(tp[0], tp[1]);
        double g3[2], worst = 0;
        for (int h = 0; h < 2; ++h) {
            const double pk = tp[h] + (1 - mode) * (both - tp[h]);
            const double need = c.max3[h].process(pk > kSafe ? 20 * std::log10(pk / kSafe) : 0.0);
            c.env3[h] = std::max(need, c.env3[h] * rel3); if (c.env3[h] < 1e-7) c.env3[h] = 0;
            const double d = c.smooth3[h].process(c.env3[h]); worst = std::max(worst, d);
            g3[h] = d > 0 ? std::pow(10.0, -d / 20) : 1.0;
        }
        traceSafety = std::max(traceSafety, worst); meterSafety = std::max(meterSafety, worst);
        const double z0 = c.d3.push(y); double z = z0;
        z *= 0.5 * (g3[0] + g3[1]);
        if (g3[0] != g3[1]) { c.shift3 = bend(z0, g3[0], g3[1]); z += c.shift3; }
        return std::clamp(z, -1.0, 1.0) * ceil_;
    }
    static constexpr double kSafe = 0.988; // -0.1 dB: folga do interpolador de pico real

    double sr = 48000, ceil_ = 1, driveTarget = 1, gainNow = -1;
    double aSplit[3]{}, aEnergy = 0, aCancel = 0, aDrive = 0, att[kBands]{}, rel[kBands]{}, charge = 0, relP = 1, l3Rel[2]{};
    int holdN[kBands]{}, holdPN = 0, flushN = 0, dcN = 0, latencySamples = 0;
    double e[kBands]{}, w[kBands]{}, cancel = 1, aDc = 0, bendNorm = 1, aMode = 0, mode = 0, modeTarget = 0;
    Half half2[2];
    OsCoefs os; std::vector<double> lp; Channel ch[2];
};
} // namespace radiolim
