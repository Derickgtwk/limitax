// Transformador de audio, reduzido ao que se ouve.
//
// O nucleo integra a tensao: o fluxo e proporcional a V/f, por isso so o grave satura. A corrente de
// magnetizacao cresce com o cubo do fluxo (folhas de dados da Sowter: 0,1% a +28 dBu e 0,5% a +34 dBu em
// 50 Hz, ou seja, x5 em 6 dB) e derruba tensao na resistencia da fonte:
//     v_saida = v - r fluxo^3,   d(fluxo)/dt = w0 v_saida - vazamento
// O 3o harmonico nasce nos cruzamentos por zero da tensao, onde o fluxo e maximo, e nao no pico da onda.
// Por isso quase nao aumenta o pico, e pode ficar depois do ganho do limiter.
#pragma once
#include <cmath>

namespace radiolim {

class IronCore {
public:
    // h3: proporcao de 3o harmonico de um seno de amplitude 1 em refHz
    void prepare(double refHz, double h3, double sr) {
        w = 2 * kPi_ * refHz / sr; r = 4 * h3; leak = 2 * kPi_ * 2.0 / sr; aFit = 1 - std::exp(-1 / (0.060 * sr)); reset();
    }
    void reset() { flux = last = num = den = 0; }
    // Completo: quando forcado, o grave tambem perde nivel, como no transformador real.
    double full(double v) { return solve(v); }
    // So o que foi criado: a parte que repete a entrada (perda de grave) e medida e devolvida.
    double harmonics(double v) {
        const double y = solve(v), i = v - y, f = flux;
        num += aFit * (i * f - num); den += aFit * (f * f - den);
        return -(i - num / (den + 1e-9) * f);
    }
private:
    static constexpr double kPi_ = 3.14159265358979323846;
    // Trapezio implicito, com Newton: estavel em qualquer nivel.
    double solve(double v) {
        const double c = flux * (1 - 0.5 * leak) + 0.5 * w * last; double f = flux;
        for (int n = 0; n < 2; ++n) {
            const double g = f * (1 + 0.5 * leak) - c - 0.5 * w * (v - r * f * f * f), d = 1 + 0.5 * leak + 1.5 * w * r * f * f;
            f -= g / d;
        }
        flux = f; last = v - r * f * f * f; return last;
    }
    double w = 0, r = 0, leak = 0, aFit = 0, flux = 0, last = 0, num = 0, den = 0;
};

// Parte linear do ferro de saida: peso no grave, brilho e giro de fase progressivo no agudo, corte
// subsonico. Fica ANTES do limiter: assim o que ela muda nos picos ja entra na conta do ganho.
class IronTone {
public:
    double lowDb = 2.0, lowHz = 90, highDb = 1.8, highHz = 11000, subHz = 9, phaseHz = 17000;
    void prepare(double sr) {
        gl = std::pow(10, lowDb / 20) - 1; aLow = coef(lowHz, sr); gh = std::pow(10, highDb / 20) - 1; aHigh = coef(highHz, sr);
        aSub = coef(subHz, sr); const double t = std::tan(kPi_ * phaseHz / sr); ap = (t - 1) / (t + 1); reset();
    }
    void reset() { zl = zh = zs = x1 = y1 = 0; }
    double process(double x) {
        x = hp(zs, aSub, x);
        const double lo = lp(zl, aLow, x), hi = x - lp(zh, aHigh, x), s = x + gl * lo + gh * hi;
        const double y = ap * s + x1 - ap * y1; x1 = s; y1 = y; return y;
    }
private:
    static constexpr double kPi_ = 3.14159265358979323846;
    static double coef(double hz, double sr) { const double g = std::tan(kPi_ * hz / sr); return g / (1 + g); }
    static double lp(double& z, double a, double x) { const double v = a * (x - z), y = v + z; z = y + v; return y; }
    static double hp(double& z, double a, double x) { return x - lp(z, a, x); }
    double gl = 0, gh = 0, aLow = 0, aHigh = 0, aSub = 0, ap = 0, zl = 0, zh = 0, zs = 0, x1 = 0, y1 = 0;
};
} // namespace radiolim
