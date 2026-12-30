// Saturacao por algoritmo, dois modos.
//
// RCA (RackStage): um estagio de amplificador reduzido ao que se ouve, com dois conjuntos de parametros
//   ajustados a simulacoes: o JFET (redesenho do derick) e a valvula (BA-2A, 1620 em triodo).
//   Mordida mistura os dois. A valvula morde porque a grade conduz nos picos (o 3o passa o 2o) e, em
//   dezenas de ms, o acoplamento carrega e desloca o ponto de trabalho (o 2o volta).
//
// Alem: o que o circuito nao pode fazer. f(x) = (tanh(k x + b) - tanh b) / (k (1 - t^2)), t = tanh b.
//   Perto de zero H2 = t k A / 2 e H3 = (1 - 3 t^2) (k A)^2 / 12: t decide a proporcao entre 2o e 3o.
//   1. Cada regiao do espectro cria os proprios harmonicos, entao grave e medio quase nao se
//      intermodulam (Fernandez-Cid et al., DAFx 1999). O som direto continua inteiro: so o que
//      foi CRIADO e somado a ele. A parte que apenas repete a entrada (compressao) e medida por
//      correlacao e retirada, entao nao ha perda de grave nem giro de fase.
//   2. O ponto de operacao acompanha o nivel: trecho baixo ainda tem cor, trecho alto nao racha.
//   3. Os produtos de diferenca (lama abaixo da regiao) e o chiado muito acima dela sao filtrados.
//   4. Mais 3o no grave, 2o puro nos medios, pouca coisa no agudo.
//   5. Mordida: quando uma nota entra, a regiao dela fica mais simetrica e recebe mais k. O 2o quase nao
//      muda e o 3o sobe. Depois relaxa, como a valvula, mas cada regiao morde sozinha.
#pragma once
#include <algorithm>
#include <cmath>

namespace radiolim {

class RackStage {
public:
    struct Params { double drive, gridWidth, gridClamp, charge, discharge, kappa, gamma, knee, beta, loadHz; };
    // Entrada 1.0 = 50 mV de pico no circuito. Ajuste e erros: README.
    static constexpr Params jfet() { return {0.550805, 0.108136, 1.0, 1e-4, 0.2, 1.33788, 1.55966, 0.25927, 0.0, 3.0}; }
    static constexpr Params tube() { return {0.888097, 0.0677602, 0.992322, 0.0339605, 0.0132148, 6.0, 1.13726, 1.91749, 0.75626, 64.7683}; }

    void prepare(const Params& q, double sr) {
        p = q; double d;
        for (int n = 0; n <= kTab; ++n) {
            const double gu = kGridLo + n * kGridStep, pv = kPlateLo + n * kPlateStep; double a, b;
            gridTab[n][0] = p.gridWidth * softplus((gu - 1) / p.gridWidth); gridTab[n][1] = kGridStep / (1 + std::exp(-(gu - 1) / p.gridWidth));
            a = plateExact(pv, b); plateTab[n][0] = a; plateTab[n][1] = b * kPlateStep;
        }
        g0 = grid(0, i0); P0 = plate(0, d); invSlope = 1 / d;
        double i; const double gg = (grid(1e-4, i) - grid(-1e-4, i)) / 2e-4; gain = gg;
        out = (1 + p.beta) / (p.drive * gg); up = p.charge * 1000 / sr; down = p.discharge * 1000 / sr;
        k = std::tan(kPi_ * p.loadHz / sr); c = 1 / (1 + k);
        const double corner = p.loadHz / (1 + p.beta), low = std::min(3.0, corner); // devolve o grave que a carga tira
        aLow = 1 - std::exp(-2 * kPi_ * low / sr); lift = corner / low - 1; reset();
    }
    void reset() { bias = z = y = e = lz = le = 0; }
    // O mesmo estagio sem as curvas: so o que ele faz de linear. Serve de referencia para o medidor.
    double linear(double x) { const double v = c * (p.drive * gain * x - lz) / (1 + c * p.beta); lz += 2 * k * v; le += aLow * (v - le); return (v + lift * le) * out; }
    double process(double x) {
        double i; const double u = grid(p.drive * x - bias, i) - g0;
        bias = std::max(0.0, bias + (i - i0) * up - bias * down);          // acoplamento carregado pela grade
        for (int n = 0; n < 2; ++n) {                                      // y = passa-altas(placa(u - beta y))
            double d; const double G = (plate(u - p.beta * y, d) - P0) * invSlope;
            y -= (y - c * (G - z)) / (1 + c * d * invSlope * p.beta);
            if (p.beta == 0) break;
        }
        z += 2 * k * y; e += aLow * (y - e);
        return (y + lift * e) * out;
    }
private:
    static constexpr double kPi_ = 3.14159265358979323846;
    static double softplus(double v) { return v > 40 ? v : std::log1p(std::exp(v)); }
    // Curvas em tabela com interpolacao de Hermite (erro abaixo de 1e-7), porque rodam em 8x.
    static constexpr int kTab = 2048;
    static constexpr double kGridLo = -2, kGridStep = 5.0 / kTab, kPlateLo = -7, kPlateStep = 11.0 / kTab;
    static double hermite(const double (*t)[2], double pos, double& slope) {
        const int n = std::min((int)pos, kTab - 1); const double f = pos - n, a = t[n][0], b = t[n + 1][0], da = t[n][1], db = t[n + 1][1];
        const double c2 = 3 * (b - a) - 2 * da - db, c3 = 2 * (a - b) + da + db;
        slope = da + f * (2 * c2 + 3 * f * c3); return a + f * (da + f * (c2 + f * c3));
    }
    double grid(double u, double& i) const {
        double s; const double pos = (u - kGridLo) / kGridStep;
        i = pos <= 0 ? 0 : pos >= kTab ? u - 1 : hermite(gridTab, pos, s); return u - p.gridClamp * i;
    }
    double plate(double v, double& d) const {
        const double pos = (v - kPlateLo) / kPlateStep;
        if (pos <= 0) { d = 0; return 0; }
        if (pos >= kTab) return plateExact(v, d);
        const double g = hermite(plateTab, pos, d); d /= kPlateStep; return g;
    }
    double plateExact(double v, double& d) const {
        const double q = std::max(-60.0, (1 + p.kappa * v) / p.knee), ex = std::exp(-q), P = p.knee * (q > 40 ? q : q + std::log1p(ex)) + 1e-30;
        const double g = std::pow(P, p.gamma); d = p.gamma * g / P * p.kappa / (1 + ex); return g;
    }
    double gridTab[kTab + 1][2], plateTab[kTab + 1][2];
    Params p{}; double g0 = 0, i0 = 0, P0 = 0, invSlope = 1, out = 1, up = 0, down = 0, k = 0, c = 1, aLow = 0, lift = 0, bias = 0, z = 0, y = 0, e = 0, lz = 0, le = 0, gain = 1;
};

class ColorEngine {
public:
    static constexpr int kN = 5; // regioes, separadas por Linkwitz-Riley de 4a ordem alinhado em fase
    struct Params {
        double split_hz[kN - 1] = {110, 350, 1100, 4000};
        double weight[kN] = {1.0, 1.0, 1.0, 0.8, 0.45};
        double t[kN] = {0.30, 0.42, 0.47, 0.50, 0.50};
        double biteWeight[kN] = {0.5, 0.7, 1.0, 1.0, 0.4}, biteK_db = 7, biteT = 0.5; // no maximo: k +7 dB, t pela metade
        double biteHeld = 0.35, biteRelax_ms = 220;                                  // fracao que fica na nota sustentada
        double follow = 0.4;            // 1 = como analogico (cor cresce com o nivel), 0 = cor constante
        double beyondMinDb = -26, beyondMaxDb = 8.3;  // k para banda em 0 dBFS
        double rcaMinDb = -24, rcaMaxDb = 12; // 50% = 0 dB: 0 dBFS equivale a 50 mV de pico na entrada do circuito
        double attack_ms = 4, release_ms = 120, floor_ = 0.03;
    } p;
    struct Svf { double a = 0, b = 0; };
    struct Coef { double g = 0, a1 = 0; };
    struct Channel { Svf lo[kN - 1][2], hi[kN - 1][2], ap[kN - 1][kN - 1]; double hp[kN] = {}, top[kN] = {}, peak[kN] = {}, yb[kN] = {}, bb[kN] = {}; };

    void prepare(double osRate, double baseRate) {
        auto a = [&](double hz) { return 1.0 - std::exp(-2 * 3.14159265358979323846 * std::min(hz, 0.4 * osRate) / osRate); };
        for (int i = 0; i < kN - 1; ++i) { const double g = std::tan(3.14159265358979323846 * p.split_hz[i] / osRate); f[i].g = g; f[i].a1 = 1 / (1 + g * (g + kQ)); }
        aCorr = 1.0 - std::exp(-1.0 / (0.030 * osRate));
        for (int i = 0; i < kN; ++i) {
            aHp[i] = a(i == 0 ? 8.0 : 0.35 * p.split_hz[i - 1]);
            aTop[i] = a(i == kN - 1 ? 1e9 : 8.0 * p.split_hz[i]);
            b[i] = std::atanh(p.t[i]); norm[i] = 1.0 / (1 - p.t[i] * p.t[i]);
        }
        for (int c = 0; c < 2; ++c) { stage[c][0].prepare(RackStage::jfet(), osRate); stage[c][1].prepare(RackStage::tube(), osRate); }
        aAtt = 1.0 - std::exp(-1.0 / (p.attack_ms * 0.001 * baseRate)); aRel = 1.0 - std::exp(-1.0 / (p.release_ms * 0.001 * baseRate));
        aSlow = 1.0 - std::exp(-1.0 / (p.biteRelax_ms * 0.001 * baseRate));
        reset();
    }
    void reset() { for (int i = 0; i < kN; ++i) { slow[i] = 0; tn[i] = p.t[i]; bn[i] = b[i]; nn[i] = norm[i]; } for (auto& c : ch) c = Channel(); for (auto& e : env) e = 0;
        for (auto& s : stage) for (auto& q : s) q.reset();
        setAmount(amount);
    }
    void setAmount(double a) {
        amount = a;
        const double curv = 2 * (p.rcaMaxDb + p.rcaMinDb); // passa por 0 dB no meio do curso
        kR = std::pow(10.0, (p.rcaMinDb + a * (p.rcaMaxDb - p.rcaMinDb - curv + curv * a)) / 20);
        K = std::pow(10.0, (p.beyondMinDb + (p.beyondMaxDb - p.beyondMinDb) * a) / 20);
    }
    void setBite(double b) { bite = b; }
    // Uma vez por amostra da taxa base: nivel de cada regiao, ligado entre os canais.
    void control() {
        for (int i = 0; i < kN; ++i) {
            const double pk = std::max(ch[0].peak[i], ch[1].peak[i]); ch[0].peak[i] = ch[1].peak[i] = 0;
            env[i] += (pk > env[i] ? aAtt : aRel) * (pk - env[i]);
            k[i] = K * p.weight[i] * std::pow(std::max(env[i], p.floor_), p.follow - 1.0);
            slow[i] += aSlow * (env[i] - slow[i]);
            if (bite > 0) {
                const double onset = std::clamp(env[i] / (slow[i] + 1e-4) - 1.0, 0.0, 1.0); // 1 = nota entrando, 0 = sustentada
                const double m = bite * p.biteWeight[i] * (p.biteHeld + (1 - p.biteHeld) * onset);
                k[i] *= std::exp(m * p.biteK_db * 0.1151292546);
                tn[i] = p.t[i] * (1 - p.biteT * m); bn[i] = std::atanh(tn[i]); nn[i] = 1.0 / (1 - tn[i] * tn[i]);
            } else { tn[i] = p.t[i]; bn[i] = b[i]; nn[i] = norm[i]; }
        }
    }
    // Devolvem so o que foi criado: saida menos entrada.
    double rca(int c, double x) {
        const double v = x * kR; double y = 0, l = 0;
        if (bite < 1) { y += (1 - bite) * stage[c][0].process(v); l += (1 - bite) * stage[c][0].linear(v); }
        if (bite > 0) { y += bite * stage[c][1].process(v); l += bite * stage[c][1].linear(v); }
        clean[c] = l / kR;
        return y / kR - x;
    }
    double clean[2] = {0, 0}; // saida do tipo RCA se nao houvesse saturacao
    double beyond(int c, double x) {
        Channel& s = ch[c]; double band[kN], rest = x, sum = 0;
        for (int i = 0; i < kN - 1; ++i) {
            double l, h, u; svf(s.lo[i][0], f[i], rest, l, h);
            svf(s.lo[i][1], f[i], l, band[i], u); svf(s.hi[i][1], f[i], h, u, rest);
            for (int j = 0; j < i; ++j) { double lo, hi; const double bp = svf(s.ap[i][j], f[i], band[j], lo, hi); band[j] = lo + hi - kQ * bp; }
        }
        band[kN - 1] = rest;
        for (int i = 0; i < kN; ++i) {
            const double v = band[i]; s.peak[i] = std::max(s.peak[i], std::fabs(v));
            double y = (std::tanh(k[i] * v + bn[i]) - tn[i]) / k[i] * nn[i];
            s.hp[i] += aHp[i] * (y - v - s.hp[i]);              // DC e tons de diferenca abaixo da regiao
            const double r0 = y - v - s.hp[i];
            s.yb[i] += aCorr * (r0 * v - s.yb[i]); s.bb[i] += aCorr * (v * v - s.bb[i]);
            const double r = r0 - s.yb[i] / (s.bb[i] + 1e-12) * v;
            s.top[i] += aTop[i] * (r - s.top[i]); sum += s.top[i];
        }
        return sum;
    }
private:
    static constexpr double kQ = 1.41421356237309505;
    // SVF TPT (Zavalishin); devolve a saida passa-banda
    static double svf(Svf& z, const Coef& c, double x, double& lo, double& hi) {
        hi = (x - (c.g + kQ) * z.a - z.b) * c.a1; const double v = c.g * hi, bp = v + z.a; z.a = bp + v;
        const double w = c.g * bp; lo = w + z.b; z.b = lo + w; return bp;
    }
    Channel ch[2]; RackStage stage[2][2]; double bite = 0; double env[kN] = {}, slow[kN] = {}, tn[kN] = {}, bn[kN] = {}, nn[kN] = {}, aSlow = 0, k[kN] = {1, 1, 1, 1, 1};
    Coef f[kN - 1]; double aCorr = 0; double aHp[kN] = {}, aTop[kN] = {}, b[kN] = {}, norm[kN] = {}, aAtt = 0, aRel = 0, kR = 1, K = 1, amount = 0;
};
} // namespace radiolim
