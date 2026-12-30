// Limiter de radio em banda larga: um unico ganho, release dependente do programa e da frequencia.
// Sem alocacao, lock ou log em process().
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "Iron.hpp"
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
    double hold_ms[kBands] = {25.0, 10.0, 4.0, 2.0};
    double release_ms[kBands] = {77.0, 45.0, 25.0, 12.0};
    double platform_charge_ms = 800.0; // reducao sustentada vira "plataforma"
    double platform_release_ms = 1500.0;
    double platform_hold_ms = 25.0;
    double look1_ms = 12.0;            // a reducao entra inteira nesse tempo, antes do pico
    double look3_ms = 1.5, hold3_ms = 10.0;
    // Modo assimetrico: largura da zona em que as duas metades conduzem juntas (1.0 = teto).
    double overlap = 0.5;
    double dc_hz = 4.0;
    IronCore::Params ironOut = {60, 0.5, 0.6, 0.12}; // transformador de saida, com a corrente DC da valvula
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
template <int OS> struct OsCoefsT {
    std::vector<double> up[OS], down;
    void prepare(double sr) {
        const int taps = OS * kPhaseTaps + 1; // impar: atraso inteiro
        // Subida: corte em Nyquist, para o detector de pico real enxergar toda a banda.
        // Descida: corta o que a curva assimetrica cria acima da faixa audivel, contra aliasing.
        auto h = kaiserLowpass(taps, 0.5 / OS, 6.0);
        for (int ph = 0; ph < OS; ++ph) {
            up[ph].assign(kPhaseTaps + 1, 0.0);
            double sum = 0;
            for (int i = 0; i * OS + ph < taps; ++i) { up[ph][i] = h[i * OS + ph]; sum += up[ph][i]; }
            for (auto& v : up[ph]) v /= sum; // ganho DC exato em todas as fases
        }
        down = kaiserLowpass(taps, std::min(0.47, 22500.0 / sr) / OS, 7.0);
    }
};
using OsCoefs = OsCoefsT<kOS>;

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
    double meterGain = 0, meterSafety = 0, meterPeak = 0; // meterPeak: reducao nova pedida por um pico
    long clamped = 0; // amostras que chegaram ao limite final (deve ficar em 0)
    double traceGain = 0, traceSafety = 0; // instantaneo, para os testes

    void prepare(double sampleRate) {
        sr = sampleRate;
        ceil_ = std::pow(10.0, p.ceiling_dbtp / 20.0);
        for (int i = 0; i < 3; ++i) aSplit[i] = 1.0 - std::exp(-2 * kPi * p.split_hz[i] / sr);
        aEnergy = onePole(4.0, sr); aDrive = onePole(15.0, sr);
        for (int k = 0; k < kBands; ++k) {
            rel[k] = 1.0 - onePole(p.release_ms[k], sr);
            holdN[k] = (int)std::lround(p.hold_ms[k] * 0.001 * sr);
        }
        charge = onePole(p.platform_charge_ms, sr); relP = 1.0 - onePole(p.platform_release_ms, sr);
        holdPN = (int)std::lround(p.platform_hold_ms * 0.001 * sr);
        const int l1 = (int)std::lround(p.look1_ms * 0.001 * sr), 
                  l3 = (int)std::lround(p.look3_ms * 0.001 * sr), half = kPhaseTaps / 2;
        os.prepare(sr);
        l3Rel[0] = std::log(p.release3_low_ms); l3Rel[1] = std::log(p.release3_high_ms);
        for (auto& c : ch) {
            c.d1.prepare(half + l1); c.dShape.prepare(2 * half); c.hIn.prepare(kPhaseTaps + 1); c.d3.prepare(half + l3);
            c.hTp.prepare(kPhaseTaps + 1);
            for (auto& m : c.max3) m.prepare(l3 + 1 + (int)std::lround(p.hold3_ms * 0.001 * sr));
            for (auto& m : c.smooth3) m.prepare(l3);
            c.hRaw.prepare(kPhaseTaps + 1); c.hShape.prepare(kOS * kPhaseTaps + 1);
            c.gPos.prepare(kPhaseTaps + 1); c.gNeg.prepare(kPhaseTaps + 1); c.dc = c.shift3 = 0;
            for (int i = 0; i <= kPhaseTaps; ++i) { c.gPos.push(1.0); c.gNeg.push(1.0); } c.shape = 0;
            c.iron.prepare(p.ironOut, sr); c.fresh.prepare(sr);
            c.env3[0] = c.env3[1] = 0; c.inHot = c.tpHot = 0;
            for (auto& a : c.lpState) a[0] = a[1] = 0;
        }
        flushN = kOS * kPhaseTaps + 8;
        latencySamples = half + l1 + 2 * half + half + l3;
        trimDelay.prepare(latencySamples);
        for (int k = 0; k < kBands; ++k) { e[k] = 0; w[k] = 0; }
        for (auto& h : half2) { h = Half(); h.ahead.prepare(l1 + 1); h.smooth.prepare(l1); }
        aDc = 1.0 - std::exp(-2 * kPi * p.dc_hz / sr);
        bendNorm = 1.0 / (std::sqrt(1 + p.overlap * p.overlap) - p.overlap);
        aMode = onePole(30.0, sr); mode = modeTarget; ironMix = ironTarget;
        clamped = 0; gainNow = -1;
        meterGain = meterSafety = meterPeak = meterHalf[0] = meterHalf[1] = 0;
    }
    int latency() const { return latencySamples; }
    void setAsymmetric(bool on) { modeTarget = on ? 1.0 : 0.0; }
    void setIron(bool on, bool clean) { ironTarget = on ? 1.0 : 0.0; for (auto& c : ch) c.iron.setClean(clean); }
    double freshPower(int c) const { return ironMix > 0 ? ch[c].fresh.power() : 0.0; }
    // Ganho final, em dB. Se passar do espaco aberto pelo threshold, o limiter aperta mais: o teto nunca sobe.
    void setDrive(double db) { driveTarget = std::pow(10.0, db / 20.0); }
    // Threshold em dB relativos ao teto (0 a -24): onde o limiter comeca a agir, antes do ganho.
    void setThreshold(double db) { threshTarget = std::pow(10.0, std::max(0.0, -db) / 20.0); }

    void process(const float* const* in, float* const* out, int n) {
#if defined(__SSE2__) || defined(_M_X64)
        const unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040);
#endif
        if (gainNow < 0) { gainNow = driveTarget; threshNow = threshTarget; }
        const double inv = 1.0 / ceil_;
        for (int i = 0; i < n; ++i) {
            gainNow += aDrive * (driveTarget - gainNow);
            if (std::fabs(gainNow - driveTarget) < 1e-9) gainNow = driveTarget;
            threshNow += aDrive * (threshTarget - threshNow);
            if (std::fabs(threshNow - threshTarget) < 1e-9) threshNow = threshTarget;
            // O sinal sobe ate o threshold encostar no teto; na saida, volta ao ganho pedido.
            const double push = std::max(gainNow, threshNow), trim = trimDelay.push(gainNow / push);
            double x[2];
            for (int c = 0; c < 2; ++c) { const double v = in[c][i]; x[c] = (std::isfinite(v) ? std::clamp(v, -1e3, 1e3) : 0.0) * push * inv; }
            mode += aMode * (modeTarget - mode); if (std::fabs(mode - modeTarget) < 1e-6) mode = modeTarget;
            if (ironMix != ironTarget) { if (ironMix == 0) for (auto& c : ch) { c.iron.reset(); c.fresh.reset(); } ironMix += aMode * (ironTarget - ironMix); if (std::fabs(ironMix - ironTarget) < 1e-5) ironMix = ironTarget; }
            double g[2]; gainComputer(x, g);
            const double relTarget = std::exp(l3Rel[1] + (l3Rel[0] - l3Rel[1]) * std::min(1.0, w[0] + 0.5 * w[1]));
            const double rel3 = 1.0 - 1.0 / (relTarget * 0.001 * sr);
            traceSafety = 0;
            for (int c = 0; c < 2; ++c) out[c][i] = (float)(output(ch[c], ch[c].d1.push(x[c]), g, rel3) * trim);
        }
#if defined(__SSE2__) || defined(_M_X64)
        _mm_setcsr(csr);
#endif
    }

private:
    struct Channel {
        double lpState[3][2];
        Delay d1, dShape, d3; History hIn, hTp, hRaw, hShape; SlidingMax max3[2]; Smoother smooth3[2];
        IronCore iron; NewSound fresh;
        History gPos, gNeg;            // ganhos atrasados, alinhados com o sinal em 4x
        double dc = 0, shift3 = 0; int shape = 0;  // deslocamento DC estimado da parte par
        double env3[2] = {0, 0}; int inHot = 0, tpHot = 0;
    };

    // Uma memoria de ganho completa por semiciclo. No modo simetrico as duas veem o mesmo
    // pico e dao o mesmo numero, e a parte assimetrica some por completo.
    struct Half { double s[kBands] = {0, 0, 0, 0}, P = 0; int hold[kBands] = {0, 0, 0, 0}, holdP = 0; SlidingMax ahead; Smoother smooth; };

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
            double hi, lo; truePeak(ch[c].hIn, ch[c].inHot, x[c], hi, lo);
            pos = std::max(pos, hi / (1 + o)); neg = std::max(neg, lo / (1 - o));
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

    // Pico entre amostras (4x) de cada semiciclo, 16 amostras depois da entrada.
    void truePeak(History& h, int& hot, double x, double& hi, double& lo) {
        h.push(x); const double y = h.data()[kPhaseTaps / 2];
        hi = std::max(0.0, y); lo = std::max(0.0, -y);
        if (std::fabs(x) > 0.4) hot = kPhaseTaps + 2;
        if (hot > 0) { --hot; for (int ph = 0; ph < kOS; ++ph) { const double v = dot(os.up[ph].data(), h.data(), kPhaseTaps + 1); hi = std::max(hi, v); lo = std::max(lo, -v); } }
    }

    double halfGain(Half& h, double pk) {
        // O maximo da janela segura a reducao ate o pico passar; a suavizacao, do mesmo tamanho,
        // chega inteira no pico. Assim nada passa do teto e nao e preciso clipper.
        const double req = h.ahead.process(pk > kTarget ? 20.0 * std::log10(pk / kTarget) : 0.0);
        double total = h.P; for (double v : h.s) total += v;
        // So o que FALTA e distribuido entre as faixas: a soma nunca passa do necessario.
        const double miss = std::max(0.0, req - total); meterPeak = std::max(meterPeak, miss);
        const bool sustaining = req > 0 && req >= total - 0.1;
        if (sustaining) h.holdP = holdPN;
        for (int k = 0; k < kBands; ++k) {
            double& s = h.s[k];
            s += w[k] * miss;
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
        // Etapa 2: aplica o ganho. No assimetrico, a parte par e calculada em 4x.
        c.hRaw.push(x); c.gPos.push(g[0]); c.gNeg.push(g[1]);
        double y = c.dShape.push(x * 0.5 * (g[0] + g[1]));
        if (g[0] != g[1]) c.shape = flushN;
        if (c.shape > 0 || c.dc != 0) {
            double sh = 0, even = 0;
            if (c.shape > 0) {
                const int m = kPhaseTaps / 2;
                for (int ph = 0; ph < kOS; ++ph) {
                    const double t = ph / (double)kOS; // interpola os ganhos entre amostras
                    const double gp = c.gPos.data()[m] + t * (c.gPos.data()[m - 1] - c.gPos.data()[m]);
                    const double gn = c.gNeg.data()[m] + t * (c.gNeg.data()[m - 1] - c.gNeg.data()[m]);
                    const double b = bend(dot(os.up[ph].data(), c.hRaw.data(), kPhaseTaps + 1), gp, gn);
                    even += b * (1.0 / kOS);
                    c.hShape.push(b);
                    if (ph == 0) sh = dot(os.down.data(), c.hShape.data(), kOS * kPhaseTaps + 1);
                }
                --c.shape;
            }
            // Tira o DC so da parte par; o resto do sinal nao passa por filtro nenhum.
            c.dc += aDc * (even + c.shift3 - c.dc); c.shift3 = 0; if (c.shape == 0 && std::fabs(c.dc) < 1e-7) c.dc = 0;
            y += sh - c.dc;
        }
        // Ferro de saida: so os harmonicos, com o nivel ja nivelado. A seguranca abaixo cuida do teto.
        if (ironMix > 0) { const double add = ironMix * c.iron.harmonics(y); c.fresh.push(y, y + add); y += add; }
        // Etapa 3: seguranca de pico real com lookahead, tambem por semiciclo.
        double tp[2]; truePeak(c.hTp, c.tpHot, y, tp[0], tp[1]);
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
        if (std::fabs(z) > 1.0) { ++clamped; z = z > 0 ? 1.0 : -1.0; } // so protecao; os testes conferem que nao atua
        return z * ceil_;
    }
    static constexpr double kSafe = 0.988; // -0.1 dB: folga do interpolador de pico real
    static constexpr double kTarget = 0.986; // o ganho principal mira logo abaixo, e a seguranca fica parada

    double sr = 48000, ceil_ = 1, driveTarget = 1, gainNow = -1, threshTarget = 1, threshNow = 1; Delay trimDelay;
    double aSplit[3]{}, aEnergy = 0, aDrive = 0, rel[kBands]{}, charge = 0, relP = 1, l3Rel[2]{};
    int holdN[kBands]{}, holdPN = 0, flushN = 0, latencySamples = 0;
    double e[kBands]{}, w[kBands]{}, aDc = 0, bendNorm = 1, aMode = 0, mode = 0, modeTarget = 0, ironMix = 0, ironTarget = 0;
    Half half2[2];
    OsCoefs os; Channel ch[2];
};
} // namespace radiolim
