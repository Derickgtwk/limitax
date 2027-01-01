// Painel, vidro e luz. Tudo calculado em luz linear, com exposicao e tone mapping no fim.
// O brilho e um bloom gaussiano exato: o perfil horizontal de cada linha de segmentos vem
// pronto numa textura (uma linha por escala) e o vertical e uma diferenca de erf.
#pragma once
static const char* const kPanelVertex = R"(#version 120
void main() { gl_Position = gl_Vertex; }
)";
static const char* const kPanelFragment = R"(#version 120
uniform sampler2D prof;      // x = painel, y = (linha * 5 + escala); rg = verde, vermelho
uniform vec4 view;           // origem x, origem y (topo), escala
uniform vec4 fader;          // x do cap do Gain, bypass
uniform vec4 extra;          // tipo Alem (0 a 1), mordida (0 a 1), saturacao ligada, x do cap do Threshold
uniform vec4 lamps;          // assimetrico, picos, saturacao (0 a 1), tempo
uniform vec4 algos;          // tecla acesa do algoritmo
uniform vec3 rowsX[6];       // x do primeiro segmento, numero de segmentos, primeiro vermelho
uniform float digits[63];    // 7 segmentos x 3 digitos x 3 mostradores, com persistencia
uniform float rowsY[6];
uniform float rowsH[6];

const float GLASS = 112.0, TY = 182.0, FY = 246.0; // fim da faixa de vidro, eixos do Threshold e do Gain
const vec3 TEAL = vec3(0.40, 0.96, 0.86);          // fosforo sem filtro, quase branco
const vec3 RED  = vec3(1.00, 0.10, 0.030);

float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
float noise1(float x, float s) { float i = floor(x), f = fract(x); f = f * f * (3.0 - 2.0 * f); return mix(hash(vec2(i, s)), hash(vec2(i + 1.0, s)), f); }
float erfa(float x) { float a = abs(x), t = 1.0 / (1.0 + a * (0.278393 + a * (0.230389 + a * (0.000972 + a * 0.078108)))); t *= t; return sign(x) * (1.0 - t * t); }
float box(vec2 p, vec2 c, vec2 h, float r) { vec2 q = abs(p - c) - h + r; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r; }
float cover(float d) { return clamp(0.5 - d * view.z, 0.0, 1.0); }

// soma da luz das seis linhas numa escala
vec2 light(vec2 p, float s, float sigma) {
    vec2 sum = vec2(0.0);
    for (int r = 0; r < 6; ++r) {
        float a = (p.y - rowsY[r]) / (sigma * 1.41421), b = (p.y - rowsY[r] - rowsH[r]) / (sigma * 1.41421);
        float v = 0.5 * (erfa(a) - erfa(b));
        sum += v * texture2D(prof, vec2(p.x / 980.0, (float(r) * 5.0 + s + 0.5) / 30.0)).rg;
    }
    return sum * 4.0;
}
vec3 tint(vec2 l) { return TEAL * l.x + RED * l.y; }

float seg(vec2 p, vec2 a, vec2 b) { vec2 d = b - a; float t = clamp(dot(p - a, d) / dot(d, d), 0.0, 1.0); return length(p - a - d * t); }
vec2 readout(vec2 p, vec2 at, int first) {            // x = nucleo aceso, y = halo
    const float S = 0.38;
    p = (p - at) / S;
    vec2 o = vec2(0.0); float ghost = 0.0;
    for (int i = 0; i < 3; ++i) {
        vec2 q = p - vec2(float(i) * 34.0 + (i == 2 ? 7.0 : 0.0), 0.0);
        q.x += (q.y - 20.0) * 0.10;
        float d[7];
        d[0] = seg(q, vec2(4.0, 0.0), vec2(18.0, 0.0));  d[1] = seg(q, vec2(22.0, 4.0), vec2(22.0, 16.0));
        d[2] = seg(q, vec2(22.0, 24.0), vec2(22.0, 36.0)); d[3] = seg(q, vec2(4.0, 40.0), vec2(18.0, 40.0));
        d[4] = seg(q, vec2(0.0, 24.0), vec2(0.0, 36.0)); d[5] = seg(q, vec2(0.0, 4.0), vec2(0.0, 16.0));
        d[6] = seg(q, vec2(4.0, 20.0), vec2(18.0, 20.0));
        for (int k = 0; k < 7; ++k) {
            float on = digits[first + i * 7 + k];
            float c = clamp(0.5 - (d[k] - 2.3) * view.z * S, 0.0, 1.0);
            o.x += on * c; ghost += c;
            o.y += on * (0.17 * exp(-d[k] * d[k] / 40.0) + 0.040 * exp(-d[k] / 16.0));
        }
    }
    float dot_ = length(p - vec2(63.0, 40.0));
    o.x += clamp(0.5 - (dot_ - 2.8) * view.z * S, 0.0, 1.0); o.y += 0.2 * exp(-dot_ * dot_ / 34.0);
    o.x += min(ghost, 1.0) * 0.010;
    return o;
}

// Tecla de plastico leitoso, iluminada por tras. A luz dela cai no metal em volta (halo).
const vec3 LAMP = vec3(0.25, 1.0, 0.035);
vec3 halo(vec2 p, vec2 at, vec2 h, float on, vec3 lamp) {
    float d = max(box(p, at, h, 2.0), 0.0);
    return lamp * on * (0.80 * exp(-d * d / 40.0) + 0.42 * exp(-d / 11.0) + 0.12 * exp(-d / 40.0));
}
vec3 well(vec3 c, vec2 p, vec2 at, vec2 h) {          // moldura preta rebaixada no metal
    float d = box(p, at, h + 5.0, 2.0);
    c = mix(c, vec3(0.006), cover(d));
    c += vec3(0.16, 0.12, 0.09) * smoothstep(1.3, 0.0, abs(d - 0.7)) * smoothstep(0.0, 6.0, p.y - at.y - h.y + 2.0);
    return c;
}
vec3 key(vec3 c, vec2 p, vec2 at, vec2 h, float on, vec3 lamp) {
    float d = box(p, at, h, 1.5); if (d > 18.0) return c;
    vec2 g = (p - at) / h;
    float edge = smoothstep(0.0, -3.0, d), core = exp(-dot(g * vec2(0.55, 0.62), g * vec2(0.55, 0.62)));
    vec3 off = vec3(0.34, 0.325, 0.31) * (1.12 - 0.22 * g.y) * (0.72 + 0.28 * edge) + vec3(0.16) * smoothstep(2.2, 0.6, p.y - at.y + h.y);
    vec3 lit = lamp * (0.85 + 1.15 * core) + vec3(0.20, 0.10, 0.09) * core + vec3(0.18) * (1.0 - edge);
    c += lamp * on * 0.5 * exp(-max(d, 0.0) / 3.0) * step(0.0, d);
    return mix(c, mix(off, lit, on), cover(d));
}
// Cap de aluminio torneado: chanfro, dois campos de frisos, vale com linha acesa no meio.
vec3 knob(vec3 c, vec2 p, vec2 at, vec2 h, float pitch, vec3 lit, vec3 spill) {
    vec2 q = p - at; if (abs(q.x) > h.x + 26.0 || abs(q.y) > h.y + 30.0) return c;
    c *= 1.0 - 0.62 * smoothstep(12.0, -6.0, box(p, at + vec2(3.0, 9.0), h, 5.0));             // sombra longa
    c *= 1.0 - 0.55 * smoothstep(3.5, -1.0, box(p, at + vec2(0.5, 1.5), h, 3.0));              // sombra de contato
    float d = box(p, at, h, 2.5); if (d > 1.0) return c;
    float v = abs(q.x) / h.x, u = q.y / h.y;
    float body = 1.10 - 0.34 * u + 0.42 * exp(-pow((u + 0.42) / 0.30, 2.0));                    // reflexo atravessado
    float f = fract(q.x / pitch), rib = mix(0.30, 1.10, smoothstep(0.10, 0.45, f) * smoothstep(1.0, 0.72, f));
    rib = mix(0.80, rib, clamp(pitch * view.z / 4.0, 0.0, 1.0));                                 // sem serrilhado em janela pequena
    float field = smoothstep(0.30, 0.36, v) * smoothstep(0.90, 0.84, v);
    float valley = 0.62 + 0.38 * smoothstep(0.0, 0.32, v);
    vec3 k = vec3(0.315, 0.292, 0.268) * body * mix(v > 0.6 ? 0.92 : valley, rib, field);
    k *= 1.0 - 0.55 * smoothstep(0.035, 0.0, abs(v - 0.33));                                     // degrau do vale
    k *= 0.55 + 0.45 * smoothstep(0.0, -2.2, d);
    k += vec3(0.42, 0.39, 0.36) * smoothstep(2.4, 0.8, q.y + h.y) + spill * 0.35;
    float line = max(abs(q.x) - h.x * 0.055, abs(q.y) - h.y * 0.80);
    k *= 1.0 - 0.75 * cover(line - 1.0);
    k += lit * (1.9 * cover(line) + 0.26 * exp(-max(line, 0.0) / 2.6)) + vec3(0.03) * cover(line);
    return mix(c, k, cover(d));
}
// Fenda funda no metal, com fita de luz ate o cap.
vec3 track(vec3 c, vec2 p, float x0, float x1, float y, float hh, float a, float b, float hotA, float hotB, float lit, vec3 rim) {
    float d = box(p, vec2((x0 + x1) * 0.5, y), vec2((x1 - x0) * 0.5 + 12.0, hh), hh); if (d > 60.0) return c;
    float w = hh * 0.36, wire = box(p, vec2((a + b) * 0.5, y), vec2(max(b - a, 0.0) * 0.5, w), w);
    vec3 col = mix(LAMP, RED * 1.25, smoothstep(-2.0, 2.0, min(p.x - hotA, hotB - p.x)));        // zona de abuso em vermelho
    c += col * lit * 0.20 * exp(-max(wire, 0.0) / 10.0);
    c += rim * smoothstep(1.3, 0.0, abs(d - 0.6)) * smoothstep(-0.2 * hh, hh, p.y - y);           // labio de baixo pega luz
    c *= 1.0 - 0.40 * smoothstep(2.5, 0.0, d) * step(p.y, y);
    c = mix(c, vec3(0.0025) + vec3(0.016) * smoothstep(-hh, hh, p.y - y), cover(d));
    c += col * lit * (1.8 * cover(wire) + 0.22 * exp(-max(wire, 0.0) / 2.6)) * cover(d);
    return c;
}
vec3 slider(vec3 c, vec2 p, float x0, float y, float v, float hot, vec3 spill) {
    float hs = x0 + 186.0 * v, lit = v > 0.0 ? (0.50 + 0.50 * v) * hot : 0.0;
    c = track(c, p, x0, x0 + 186.0, y, 4.5, x0 - 5.0, hs, 9e3, 9e3, lit, vec3(0.20, 0.15, 0.11));
    return knob(c, p, vec2(hs, y), vec2(12.0, 11.5), 2.0, LAMP * lit, spill);
}

void main() {
    vec2 p = vec2(gl_FragCoord.x - view.x, view.y - gl_FragCoord.y) / view.z;
    if (p.x < 0.0 || p.x > 980.0 || p.y < 0.0 || p.y > 292.0) { gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
    vec2 l3 = light(p, 3.0, 32.0), l4 = light(p, 4.0, 100.0);
    vec3 spill = tint(l3) * 0.10 + tint(l4) * 0.22, c;

    if (p.y < GLASS) {
        // faixa de vidro preto, de ponta a ponta
        vec2 l0 = light(p, 0.0, 0.45), l1 = light(p, 1.0, 2.2), l2 = light(p, 2.0, 8.0);
        vec3 g = vec3(0.0018, 0.0016, 0.0018);
        // grade de fios azulados que se ve atras do vidro
        float gx = abs(fract((p.x - 48.0) / 12.0 + 0.5) - 0.5) * 12.0;
        float zone = max(max(smoothstep(30.0, 44.0, p.x) * smoothstep(490.0, 476.0, p.x), smoothstep(636.0, 650.0, p.x) * smoothstep(796.0, 782.0, p.x)), smoothstep(808.0, 822.0, p.x) * smoothstep(966.0, 954.0, p.x));
        g += vec3(0.010, 0.013, 0.030) * smoothstep(0.7, 0.0, gx) * zone * smoothstep(20.0, 30.0, p.y) * smoothstep(100.0, 90.0, p.y);
        vec3 em = tint(l0) * 1.75 + tint(l1) * 0.36 + tint(l2) * 0.30 + tint(l3) * 0.075 + tint(l4) * 0.022;
        // linha de pontos sempre acesa: marca a escala mesmo em silencio
        for (int r = 0; r < 6; ++r) {
            float n = (p.x - rowsX[r].x) / 6.0; if (n < 0.0 || n >= rowsX[r].y) continue;
            bool red = floor(n) >= rowsX[r].z, up = r == 0 || r == 2 || r == 4;
            float bot = rowsY[r] + rowsH[r] - 1.2, top = rowsY[r] + 1.2, y = up == (red && r < 2) ? top : bot;
            float q = max(abs(fract(n) * 6.0 - 2.1) - 2.1, abs(p.y - y) - 1.0);
            em += (red ? RED : TEAL) * (0.62 * cover(q) + 0.05 * exp(-max(q, 0.0) / 2.5));
        }
        // etiquetas acesas: Left, Peak, Right
        for (int i = 0; i < 3; ++i) {
            float b = box(p, vec2(460.0, 42.0 + 18.0 * float(i)), vec2(20.0, 6.5), 0.8);
            vec3 t = i == 1 ? RED * (0.075 + 1.8 * lamps.y) : TEAL * 0.62;
            em += t * (cover(b) + 0.28 * exp(-max(b, 0.0) / 4.0) * step(0.0, b) + 0.10 * exp(-max(b, 0.0) / 16.0));
        }
        vec2 ro = readout(p, vec2(495.0, 52.0), 0) + readout(p, vec2(544.0, 52.0), 21) + readout(p, vec2(593.0, 52.0), 42);
        g += em + TEAL * (ro.x * 1.55 + ro.y);
        // reflexos: a sala no vidro, e o painel claro na borda de baixo
        float room = exp(-pow((p.x - 250.0 - p.y * 1.4) / 150.0, 2.0)) * 0.7 + exp(-pow((p.x - 800.0 - p.y * 1.1) / 90.0, 2.0)) * 0.5;
        g += vec3(0.0125, 0.0085, 0.0080) * room * (1.0 - 0.45 * p.y / GLASS) + vec3(0.0050) * smoothstep(60.0, 0.0, p.y);
        g += vec3(0.050, 0.034, 0.025) * smoothstep(GLASS - 9.0, GLASS, p.y);
        g += vec3(0.16, 0.15, 0.15) * smoothstep(1.8, 0.4, p.y);
        c = g;
    } else {
        // aluminio jateado champanhe, luz de cima
        float grit = hash(floor(p * 1.6)) * 0.55 + hash(floor(p * vec2(0.55, 0.9)) + 7.0) * 0.45;
        float sheen = 0.86 + 0.24 * exp(-pow((p.x - 300.0 - (p.y - 200.0) * 0.5) / 270.0, 2.0)) + 0.16 * exp(-pow((p.x - 820.0) / 170.0, 2.0));
        c = vec3(0.272, 0.174, 0.118) * sheen * (0.955 + 0.09 * grit) * (1.13 - 0.30 * (p.y - GLASS) / 180.0);
        c += spill * 0.55;
        // sombra da faixa de vidro, que avanca sobre o painel
        c *= 1.0 - 0.80 * smoothstep(GLASS + 13.0, GLASS + 3.0, p.y);
        c = mix(c, vec3(0.045, 0.032, 0.025), smoothstep(GLASS + 4.5, GLASS + 3.5, p.y));
        c += vec3(0.20, 0.15, 0.12) * smoothstep(1.2, 0.0, abs(p.y - GLASS - 0.8));

        vec2 kp = vec2(30.0, 26.0), one = vec2(28.0, 26.0);
        float ky = 176.0; vec2 slim = vec2(53.1, 8.0); vec3 stop = RED * 1.5;
        vec3 keys = halo(p, vec2(541.0, ky), kp, 1.0 - lamps.x, LAMP) + halo(p, vec2(602.0, ky), kp, lamps.x, LAMP)
                  + halo(p, vec2(690.0, ky), kp, (1.0 - extra.x) * extra.z, LAMP) + halo(p, vec2(751.0, ky), kp, extra.x * extra.z, LAMP)
                  + halo(p, vec2(837.0, ky), one, view.w, LAMP) + halo(p, vec2(921.0, ky), one, fader.y, stop);
        for (int i = 0; i < 4; ++i) { float on = i == 0 ? algos.x : i == 1 ? algos.y : i == 2 ? algos.z : algos.w; keys += 0.8 * halo(p, vec2(569.1 + 107.25 * float(i), 130.0), slim, on, LAMP); }
        c += keys * (0.52 + 0.16 * grit) * smoothstep(GLASS + 2.0, GLASS + 16.0, p.y);
        // junta entre os dois modulos
        float joint = abs(p.x - 482.0), below = smoothstep(GLASS + 4.0, GLASS + 6.0, p.y);
        c *= 1.0 - 0.90 * smoothstep(1.7, 0.6, joint) * below; c += vec3(0.10, 0.075, 0.06) * smoothstep(1.0, 0.0, abs(p.x - 484.4)) * below;
        c = well(c, p, vec2(571.5, ky), vec2(60.5, 26.0)); c = well(c, p, vec2(720.5, ky), vec2(60.5, 26.0)); c = well(c, p, vec2(837.0, ky), one); c = well(c, p, vec2(921.0, ky), one);
        c = well(c, p, vec2(730.0, 130.0), vec2(214.0, 8.0));
        for (int i = 0; i < 4; ++i) { float on = i == 0 ? algos.x : i == 1 ? algos.y : i == 2 ? algos.z : algos.w; c = key(c, p, vec2(569.1 + 107.25 * float(i), 130.0), slim, on, LAMP); }
        c = key(c, p, vec2(541.0, ky), kp, 1.0 - lamps.x, LAMP); c = key(c, p, vec2(602.0, ky), kp, lamps.x, LAMP);
        c = key(c, p, vec2(690.0, ky), kp, (1.0 - extra.x) * extra.z, LAMP); c = key(c, p, vec2(751.0, ky), kp, extra.x * extra.z, LAMP);
        c = key(c, p, vec2(837.0, ky), one, view.w, LAMP); c = key(c, p, vec2(921.0, ky), one, fader.y, stop);
        c = slider(c, p, 518.0, 254.0, lamps.z, 1.0, spill);
        c = slider(c, p, 757.0, 254.0, extra.y, step(0.001, lamps.z), spill);

        // Drive: placa preta anodizada embutida no metal, fenda e cap grande
        float plate = box(p, vec2(240.0, 201.0), vec2(224.0, 69.0), 4.0);
        if (plate < 4.0) {
            c += vec3(0.24, 0.18, 0.13) * smoothstep(1.4, 0.0, abs(plate - 0.8)) * smoothstep(215.0, 270.0, p.y);
            c *= 1.0 - 0.55 * smoothstep(2.0, 0.0, plate) * smoothstep(150.0, 134.0, p.y);
            float brush = noise1(p.x * 0.05 + hash(vec2(floor(p.y * 2.0), 5.0)) * 40.0, floor(p.y * 2.0));
            vec3 b = vec3(0.0125, 0.0120, 0.0122) * (0.80 + 0.40 * brush) * (1.0 + 0.9 * exp(-pow((p.x - 330.0 + (p.y - 200.0) * 0.8) / 90.0, 2.0)));
            b *= 1.0 - 0.60 * smoothstep(-7.0, 0.0, plate) * smoothstep(160.0, 134.0, p.y);        // sombra do rebaixo
            b += spill * 0.05;
            c = mix(c, b, cover(plate));
        }
        // Threshold desce da direita para a esquerda; Gain sobe da esquerda para a direita. 14 px por dB.
        vec3 edge = vec3(0.060, 0.056, 0.052);
        float tv = (440.0 - extra.w) / 336.0, gv = (fader.x - 104.0) / 336.0;
        float tl = tv > 0.0 ? 0.60 + 0.40 * tv : 0.0, gl = gv > 0.0 ? 0.60 + 0.40 * gv : 0.0;
        c = track(c, p, 104.0, 440.0, TY, 4.5, extra.w, 445.0, 0.0, 272.0, tl, edge);
        c = track(c, p, 104.0, 440.0, FY, 4.5, 99.0, fader.x, 272.0, 9e3, gl, edge);
        c = knob(c, p, vec2(extra.w, TY), vec2(12.0, 11.5), 2.0, mix(LAMP, RED * 1.25, smoothstep(0.49, 0.52, tv)) * max(tl, 0.35), spill);
        c = knob(c, p, vec2(fader.x, FY), vec2(12.0, 11.5), 2.0, mix(LAMP, RED * 1.25, smoothstep(0.49, 0.52, gv)) * max(gl, 0.35), spill);
        c *= 1.0 - 0.65 * smoothstep(289.0, 292.0, p.y);
    }
    float side = min(p.x, 980.0 - p.x); c *= 1.0 - 0.55 * smoothstep(3.0, 0.0, side);

    // olho: brilho forte satura para o branco
    c *= 1.55;
    float hot = max(c.r, max(c.g, c.b));
    c = mix(c, vec3(hot), 0.30 * smoothstep(1.8, 7.0, hot));
    c = 1.0 - exp(-c);
    c = pow(c, vec3(1.0 / 2.2));
    c += (hash(gl_FragCoord.xy + lamps.w) - 0.5) / 255.0;                        // dither contra faixas
    gl_FragColor = vec4(c, 1.0);
}
)";
