// Transformadores do preamp RCA (BA-2A), reduzidos ao que se ouve.
//
// O nucleo integra a tensao: o fluxo e proporcional a V/f, por isso so o grave satura. A corrente de
// magnetizacao tem uma parte que cresce com o quadrado do fluxo (histerese, presente ja em nivel baixo) e
// outra com o cubo (o nucleo chegando ao limite), e derruba tensao na resistencia da fonte:
//     v_nucleo = v - m(fluxo),   d(fluxo)/dt = w0 v_nucleo - vazamento
// No transformador de saida, a corrente DC da valvula desloca o fluxo, e aparece tambem o 2o harmonico.
// No modo limpo (tipo Alem) o nucleo so recebe o grave, entao os medios nao se misturam com ele.
// So o que foi criado e somado ao som: a perda de grave de um nucleo forcado e medida e devolvida.
#pragma once
#include <algorithm>
#include <cmath>

namespace radiolim {

// Quanto do som e novo: energia do que nao existia na entrada sobre a energia total.
// A parte que so repete a referencia, com outro volume, e descontada.
class NewSound {
public:
    void prepare(double sr) { a = 1 - std::exp(-1 / (0.080 * sr)); reset(); }
    void reset() { rr = ry = yy = 0; }
    void push(double ref, double y) { rr += a * (ref * ref - rr); ry += a * (ref * y - ry); yy += a * (y * y - yy); }
    double power() const { return yy < 1e-7 ? 0.0 : std::max(0.0, yy - ry * ry / (rr + 1e-15)) / yy; }
private:
    double a = 0, rr = 0, ry = 0, yy = 0;
};

class IronCore {
public:
    struct Params { double refHz, square, cube, dc; };
    void prepare(const Params& q, double sr) {
        p = q; w = 2 * kPi_ * p.refHz / sr; leak = 2 * kPi_ * 2.0 / sr; aFit = 1 - std::exp(-1 / (0.060 * sr)); aDc = 1 - std::exp(-2 * kPi_ * 5 / sr);
        gc = std::tan(kPi_ * 180 / sr); g1 = 1 / (1 + gc * (gc + 1.41421356)); aClean = 1 - std::exp(-1 / (0.030 * sr));
        double d; m0 = law(p.dc, d); reset();
    }
    void reset() { flux = last = num = den = mf = mi = off = za = zb = 0; clean = cleanTo; }
    void setClean(bool on) { cleanTo = on ? 1.0 : 0.0; }
    double harmonics(double v) {
        const double hi = (v - (gc + 1.41421356) * za - zb) * g1, a = gc * hi, bp = a + za, b = gc * bp, lo = b + zb; za = bp + a; zb = lo + b;
        clean += aClean * (cleanTo - clean); if (std::fabs(clean - cleanTo) < 1e-6) clean = cleanTo;
        const double i = solve(v + clean * (lo - v)), f = flux;
        // Ajuste em torno das medias: com DC o fluxo se desloca, e sem descontar isso sobraria fundamental no residuo.
        mf += aFit * (f - mf); mi += aFit * (i - mi); const double fa = f - mf, ia = i - mi;
        num += aFit * (ia * fa - num); den += aFit * (fa * fa - den);
        const double r = num / (den + 1e-9) * fa - ia; off += aDc * (r - off); return r - off;
    }
private:
    static constexpr double kPi_ = 3.14159265358979323846;
    double law(double f, double& d) const { const double a = std::fabs(f); d = 2 * p.square * a + 3 * p.cube * f * f; return f * (p.square * a + p.cube * f * f); }
    // Corrente a mais em torno do ponto de repouso. Sempre crescente com o fluxo: sem isso o nucleo teria dois repousos e pularia de um para o outro.
    double mag(double f, double& d) const { double e; const double y = law(f + p.dc, e) - m0; d = e; return y; }
    // Trapezio implicito, com Newton: estavel em qualquer nivel.
    double solve(double v) {
        const double h = 1 + 0.5 * leak, c = flux * (1 - 0.5 * leak) + 0.5 * w * last; double f = flux, d, m = 0;
        for (int n = 0; n < 3; ++n) { m = mag(f, d); f -= (f * h - c - 0.5 * w * (v - m)) / std::max(0.5, h + 0.5 * w * d); }
        m = mag(f, d); flux = f; last = v - m; return m;
    }
    Params p{}; double w = 0, leak = 0, aFit = 0, aDc = 0, m0 = 0, flux = 0, last = 0, num = 0, den = 0, mf = 0, mi = 0, off = 0, gc = 0, g1 = 0, za = 0, zb = 0, aClean = 0, clean = 0, cleanTo = 0;
};

// Resposta dos dois transformadores juntos: o manual do BA-2A garante +-1,5 dB de 30 Hz a 15 kHz.
class IronTone {
public:
    double lowHz = 14; bool on = true;
    void prepare(double sr) { aLow = coef(lowHz, sr); const double g = 2 * std::tan(kPi_ * 15000 / sr); aHigh = g / (1 + g); /* -1 dB em 15 kHz */ reset(); }
    void reset() { zl = zh = 0; }
    double process(double x) { if (!on) return x; const double y = x - lp(zl, aLow, x); return lp(zh, aHigh, y); }
private:
    static constexpr double kPi_ = 3.14159265358979323846;
    static double coef(double hz, double sr) { const double g = std::tan(kPi_ * hz / sr); return g / (1 + g); }
    static double lp(double& z, double a, double x) { const double v = a * (x - z), y = v + z; z = y + v; return y; }
    double aLow = 0, aHigh = 0, zl = 0, zh = 0;
};
} // namespace radiolim
