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
uniform float fader;         // x do cap do Drive
uniform vec4 extra;          // tipo Alem (0 a 1), mordida (0 a 1), saturacao ligada, livre
uniform vec4 lamps;          // assimetrico, picos, saturacao (0 a 1), tempo
uniform float digits[21];    // 7 segmentos x 3, com persistencia
uniform float rowsY[5];
uniform float rowsH[5];

const vec4 WIN = vec4(64.0, 22.0, 664.0, 198.0);   // janela do display: x0 y0 x1 y1
const float FY = 231.0;                            // eixo do fader de Drive
const vec3 TEAL = vec3(0.10, 1.00, 0.72);
const vec3 RED  = vec3(1.00, 0.13, 0.035);

float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
float noise1(float x, float s) { float i = floor(x), f = fract(x); f = f * f * (3.0 - 2.0 * f); return mix(hash(vec2(i, s)), hash(vec2(i + 1.0, s)), f); }
float erfa(float x) { float a = abs(x), t = 1.0 / (1.0 + a * (0.278393 + a * (0.230389 + a * (0.000972 + a * 0.078108)))); t *= t; return sign(x) * (1.0 - t * t); }
float box(vec2 p, vec2 c, vec2 h, float r) { vec2 q = abs(p - c) - h + r; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r; }
float cover(float d) { return clamp(0.5 - d * view.z, 0.0, 1.0); }

// soma da luz das cinco linhas numa escala
vec2 light(vec2 p, float s, float sigma) {
    vec2 sum = vec2(0.0);
    for (int r = 0; r < 5; ++r) {
        float a = (p.y - rowsY[r]) / (sigma * 1.41421), b = (p.y - rowsY[r] - rowsH[r]) / (sigma * 1.41421);
        float v = 0.5 * (erfa(a) - erfa(b));
        sum += v * texture2D(prof, vec2(p.x / 980.0, (float(r) * 5.0 + s + 0.5) / 25.0)).rg;
    }
    return sum * 4.0;
}
vec3 tint(vec2 l) { return TEAL * l.x + RED * l.y; }

float seg(vec2 p, vec2 a, vec2 b) { vec2 d = b - a; float t = clamp(dot(p - a, d) / dot(d, d), 0.0, 1.0); return length(p - a - d * t); }
vec2 readout(vec2 p) {
    p = (p - vec2(604.0, 220.0)) / 0.54 + vec2(628.0, 62.0);       // x = nucleo aceso, y = halo
    vec2 o = vec2(0.0); float ghost = 0.0;
    for (int i = 0; i < 3; ++i) {
        vec2 q = p - vec2(632.0 + float(i) * 33.0 + (i == 2 ? 7.0 : 0.0), 62.0);
        q.x += (q.y - 20.0) * 0.12;
        float d[7];
        d[0] = seg(q, vec2(4.0, 0.0), vec2(18.0, 0.0));  d[1] = seg(q, vec2(22.0, 4.0), vec2(22.0, 16.0));
        d[2] = seg(q, vec2(22.0, 24.0), vec2(22.0, 36.0)); d[3] = seg(q, vec2(4.0, 40.0), vec2(18.0, 40.0));
        d[4] = seg(q, vec2(0.0, 24.0), vec2(0.0, 36.0)); d[5] = seg(q, vec2(0.0, 4.0), vec2(0.0, 16.0));
        d[6] = seg(q, vec2(4.0, 20.0), vec2(18.0, 20.0));
        for (int k = 0; k < 7; ++k) {
            float on = digits[i * 7 + k];
            float c = clamp(0.5 - (d[k] - 2.4) * view.z * 0.54, 0.0, 1.0);
            o.x += on * c; ghost += c;
            o.y += on * (0.20 * exp(-d[k] * d[k] / 34.0) + 0.045 * exp(-d[k] / 13.0));
        }
    }
    float dot_ = length(p - vec2(692.0, 102.0));
    o.x += clamp(0.5 - (dot_ - 2.8) * view.z * 0.54, 0.0, 1.0); o.y += 0.2 * exp(-dot_ * dot_ / 34.0);
    o.x += min(ghost, 1.0) * 0.012;
    return o;
}

vec3 screw(vec3 c, vec2 p, vec2 at, float ang, vec3 spill) {
    vec2 q = p - at; float r = length(q); if (r > 13.0) return c;
    c *= 1.0 - 0.55 * smoothstep(13.0, 8.0, r);
    float n = 0.5 + 0.5 * dot(normalize(q + 0.001), vec2(-0.5, -0.86));
    vec3 m = vec3(0.10, 0.105, 0.11) * (0.5 + 1.6 * n * smoothstep(5.0, 8.5, r) + 0.55) + spill * 0.5;
    vec2 s = vec2(cos(ang) * q.x + sin(ang) * q.y, -sin(ang) * q.x + cos(ang) * q.y);
    float cross_ = min(max(abs(s.x) - 1.1, abs(s.y) - 5.0), max(abs(s.y) - 1.1, abs(s.x) - 5.0));
    m *= 1.0 - 0.85 * cover(cross_);
    return mix(c, m, cover(r - 8.6));
}

// Tecla iluminada por dentro. A luz dela cai no metal em volta (halo) antes de a tecla ser desenhada.
const vec3 LAMP = vec3(1.0, 0.36, 0.05);
vec3 halo(vec2 p, vec2 at, vec2 h, float on) {
    float d = max(box(p, at, h, 3.0), 0.0);
    return LAMP * on * (0.95 * exp(-d * d / 26.0) + 0.42 * exp(-d / 9.0) + 0.10 * exp(-d / 34.0));
}
vec3 key(vec3 c, vec2 p, vec2 at, vec2 h, float on, vec3 spill) {
    float well = box(p, at, h + 2.5, 4.5);
    c = mix(c, vec3(0.0015) + LAMP * on * 0.55, cover(well));
    vec2 q = p - at - vec2(0.0, on * 0.8); float d = box(p, at + vec2(0.0, on * 0.8), h, 2.5), y = q.y / h.y;
    vec3 off = vec3(0.034, 0.036, 0.038) * (1.25 - 0.55 * y) + vec3(0.075) * smoothstep(-0.76, -0.94, y) + spill * 0.16;
    vec2 g = q / h; float core = exp(-dot(g * vec2(0.62, 0.80), g * vec2(0.62, 0.80)));   // lampada atras do centro
    vec3 lit = LAMP * (0.55 + 1.75 * core) + vec3(0.55, 0.30, 0.10) * core * core * core + vec3(0.25) * smoothstep(-0.76, -0.94, y);
    return mix(c, mix(off, lit, on), cover(d));
}
// Trilho com filamento e cap pequeno: Saturacao e Mordida.
vec3 slider(vec3 c, vec2 p, float y, float v, float hot, vec3 spill) {
    float x0 = 762.0, x1 = 876.0, hs = mix(x0, x1, v), rail = box(p, vec2(819.0, y), vec2(61.0, 2.6), 2.6);
    c *= 1.0 - 0.45 * smoothstep(4.0, 0.0, rail); c = mix(c, vec3(0.0015) + spill * 0.05, cover(rail));
    if (v > 0.0) {
        float heat = (0.35 + 0.65 * v) * hot, wire = box(p, vec2((x0 - 3.0 + hs) * 0.5, y), vec2((hs - x0 + 3.0) * 0.5, 1.3), 1.3);
        c += vec3(1.0, 0.30, 0.04) * heat * (4.5 * cover(wire) + 0.22 * exp(-max(wire, 0.0) / 5.0) + 0.05 * exp(-max(wire, 0.0) / 20.0));
    }
    vec2 q = p - vec2(hs, y);
    c *= 1.0 - 0.65 * smoothstep(7.0, -3.0, box(p, vec2(hs + 2.0, y + 4.0), vec2(8.0, 9.0), 3.0));
    vec3 k = vec3(0.060) * (1.0 - 0.5 * q.x / 8.0) * (1.15 - 0.35 * q.y / 10.0) + spill * 0.4;
    k += vec3(1.0, 0.30, 0.04) * v * hot * 0.30 * smoothstep(-1.0, -8.0, q.x);
    k = mix(k, vec3(0.62, 0.60, 0.54), cover(abs(q.x) - 1.0));
    return mix(c, k, cover(box(p, vec2(hs, y), vec2(8.0, 9.5), 2.0)));
}

void main() {
    vec2 p = vec2(gl_FragCoord.x - view.x, view.y - gl_FragCoord.y) / view.z;
    if (p.x < 0.0 || p.x > 980.0 || p.y < 0.0 || p.y > 272.0) { gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0); return; }

    vec2 l3 = light(p, 3.0, 32.0), l4 = light(p, 4.0, 100.0);
    vec3 spill = tint(l3) * 0.20 + tint(l4) * 0.42 + TEAL * 0.010 * exp(-length((p - vec2(634.0, 231.0)) / vec2(60.0, 40.0)));

    // aluminio escovado preto: riscos horizontais longos, luz de cima
    float grain = noise1(p.x * 0.035 + hash(vec2(floor(p.y * 1.5), 3.0)) * 50.0, floor(p.y * 1.5)) * 0.6 + hash(vec2(floor(p.x * 0.4), floor(p.y * 2.0))) * 0.4;
    float sheen = 0.75 + 0.55 * exp(-pow((p.x - 300.0 - (p.y - 100.0) * 0.6) / 260.0, 2.0)) + 0.25 * exp(-pow((p.x - 870.0) / 120.0, 2.0));
    vec3 c = vec3(0.0185, 0.0192, 0.0208) * sheen * (0.72 + 0.56 * grain) * (1.18 - 0.36 * p.y / 272.0);
    c += spill * (0.16 + 0.34 * grain);                          // o display ilumina os riscos do metal
    c += vec3(0.10) * smoothstep(1.6, 0.4, p.y) ; c *= 1.0 - 0.75 * smoothstep(270.0, 272.0, p.y);

    // luz das teclas acesas sobre o metal
    vec2 kh = vec2(55.0, 13.0), wide = vec2(115.0, 13.0);
    vec3 keys = halo(p, vec2(745.0, 45.0), kh, 1.0 - lamps.x) + halo(p, vec2(865.0, 45.0), kh, lamps.x)
              + halo(p, vec2(745.0, 91.0), kh, (1.0 - extra.x) * extra.z) + halo(p, vec2(865.0, 91.0), kh, extra.x * extra.z) + halo(p, vec2(805.0, 131.0), wide, view.w);
    c += keys * (0.16 + 0.55 * grain); spill += keys * 0.22;

    // orelhas do rack
    float ear = min(abs(p.x - 46.0), abs(p.x - 934.0));
    c *= 1.0 - 0.7 * smoothstep(1.4, 0.3, ear); c += vec3(0.03) * smoothstep(1.0, 0.0, abs(ear - 2.0));
    vec2 e = vec2(p.x < 490.0 ? 23.0 : 957.0, p.y < 136.0 ? 42.0 : 230.0);
    float hole = box(p, e, vec2(14.0, 8.5), 8.5);
    c = mix(c, vec3(0.002) + vec3(0.05) * smoothstep(-2.0, 0.0, hole) * step(e.y, p.y), cover(hole));
    c = screw(c, p, e, p.x < 490.0 ? 0.5 + e.y * 0.01 : 1.1 - e.y * 0.013, spill);

    // janela do display
    vec2 wc = vec2(WIN.x + WIN.z, WIN.y + WIN.w) * 0.5, wh = vec2(WIN.z - WIN.x, WIN.w - WIN.y) * 0.5;
    float w = box(p, wc, wh, 5.0);
    float bez = box(p, wc, wh + 5.0, 8.0);
    float up = clamp((p.y - wc.y) / wh.y, -1.0, 1.0);
    vec3 bevel = vec3(0.010) + vec3(0.075) * smoothstep(0.6, 1.0, up) + spill * 0.85;
    c = mix(c, bevel, cover(bez));
    if (w < 1.0) {
        vec2 l0 = light(p, 0.0, 0.7), l1 = light(p, 1.0, 2.5), l2 = light(p, 2.0, 9.0);
        vec3 g = vec3(0.0016, 0.0030, 0.0030);
        // anodos apagados e malha da grade
        float cell = fract((p.x - 104.0) / 12.0);
        for (int r = 0; r < 5; ++r)
            if (p.x > 104.0 && p.x < 584.0 && p.y > rowsY[r] && p.y < rowsY[r] + rowsH[r] && cell < 0.80) g += vec3(0.0060, 0.0100, 0.0092);
        vec2 hx = vec2(p.x + p.y * 0.577, p.y * 1.155) * 0.55;
        float mesh = 1.0 - 0.10 * step(0.80, max(fract(hx.x), fract(hx.y)));
        vec3 em = tint(l0) * 1.55 * mesh + tint(l1) * 0.42 + tint(l2) * 0.42 + tint(l3) * 0.34 + tint(l4) * 0.30;
        float pk = box(p, vec2(624.0, 124.0), vec2(25.0, 8.0), 2.0);
        em += RED * (lamps.y * (1.8 * cover(abs(pk + 1.2) - 1.2) + 0.55 * exp(-pk * pk / 30.0) + 0.24 * exp(-abs(pk) / 22.0)));
        g += em;
        // filamentos: fios finos e quentes na frente dos anodos
        for (int i = 0; i < 4; ++i) { float fy = 38.0 + float(i) * 47.0; g += vec3(0.055, 0.013, 0.002) * exp(-pow((p.y - fy) / 0.55, 2.0)); }
        // vidro: reflexo da sala e reflexo interno do proprio brilho, deslocado
        float refl = smoothstep(0.0, 1.0, 1.0 - (p.y - WIN.y) / 62.0 - (p.x - WIN.x) * 0.00055);
        g += vec3(0.0085, 0.0095, 0.0110) * refl;
        g += tint(light(p - vec2(3.0, 6.0), 1.0, 2.5)) * 0.030;
        g *= 1.0 - 0.55 * smoothstep(-7.0, 0.0, w);
        c = mix(c, g, cover(w));
    }

    // fader de Drive: trilho largo, embaixo do display, como o nivel de entrada de um deck
    float bed = box(p, vec2(344.0, FY), vec2(262.0, 15.0), 3.0);
    c = mix(c, c * 0.42 + spill * 0.02, cover(bed)); c += vec3(0.035) * smoothstep(1.2, 0.0, abs(bed)) * smoothstep(FY, FY + 10.0, p.y);
    float slot = box(p, vec2(344.0, FY), vec2(252.0, 3.0), 3.0);
    c = mix(c, vec3(0.0015) + spill * 0.05, cover(slot));
    c += vec3(0.05) * smoothstep(1.0, 0.0, abs(slot - 0.8)) * step(FY, p.y);
    vec2 fc = vec2(fader, FY);
    float sh = box(p, fc + vec2(4.0, 7.0), vec2(23.0, 13.0), 5.0);
    c *= 1.0 - 0.72 * smoothstep(12.0, -4.0, sh);
    float cap = box(p, fc, vec2(23.0, 13.5), 3.0);
    if (cap < 1.0) {
        vec2 q = p - fc; float v = q.x / 23.0;
        float slope = v < -0.66 ? -1.0 : (v > 0.66 ? 1.0 : v * 0.55);          // chanfros e concavidade
        float ridge = 0.80 + 0.20 * smoothstep(0.25, 0.60, abs(fract(q.x / 3.0) - 0.5));
        float lum = 0.062 * (1.0 - 0.55 * slope) * (abs(v) < 0.66 ? ridge : 1.15) * (1.15 - 0.30 * q.y / 13.0);
        vec3 k = vec3(lum) * vec3(1.0, 1.01, 1.04);
        float side = smoothstep(4.0, -13.0, q.y);
        k += spill * (0.30 + 1.9 * side * side);                                 // luz do display na borda de cima
        k = mix(k, vec3(0.62, 0.60, 0.54) + spill * 1.2, cover(abs(q.x) - 1.1));
        c = mix(c, k, cover(cap));
    }
    // mostrador do Drive, ao lado do fader
    float mini = box(p, vec2(639.0, FY), vec2(25.0, 15.0), 3.0);
    if (mini < 14.0) {
        vec2 ro = readout(p);
        c = mix(c, vec3(0.010) + vec3(0.06) * smoothstep(FY + 8.0, FY + 17.0, p.y), cover(mini - 2.0));
        c = mix(c, vec3(0.0016, 0.0030, 0.0030) + TEAL * (ro.x * 1.7 + ro.y), cover(mini));
        c += TEAL * ro.y * 0.05 * step(0.0, mini);
    }

    c = key(c, p, vec2(745.0, 45.0), kh, 1.0 - lamps.x, spill); c = key(c, p, vec2(865.0, 45.0), kh, lamps.x, spill);
    c = key(c, p, vec2(745.0, 91.0), kh, (1.0 - extra.x) * extra.z, spill); c = key(c, p, vec2(865.0, 91.0), kh, extra.x * extra.z, spill);
    c = key(c, p, vec2(805.0, 131.0), wide, view.w, spill);
    c = slider(c, p, 170.0, lamps.z, 1.0, spill);
    c = slider(c, p, 199.0, extra.y, step(0.001, lamps.z), spill);

    // olho: brilho forte satura para o branco
    c *= 1.55;
    float hot = max(c.r, max(c.g, c.b));
    c = mix(c, vec3(hot), 0.34 * smoothstep(1.8, 7.0, hot));
    c = 1.0 - exp(-c);
    c = pow(c, vec3(1.0 / 2.2));
    c += (hash(gl_FragCoord.xy + lamps.w) - 0.5) / 255.0;                        // dither contra faixas
    gl_FragColor = vec4(c, 1.0);
}
)";
