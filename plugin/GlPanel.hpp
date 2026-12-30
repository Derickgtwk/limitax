// Desenha o painel iluminado com um shader GLSL 1.20 (OpenGL 2.0), direto no contexto do DPF.
#pragma once
#include "OpenGL-include.hpp"
#include <GL/glext.h>
#include "PanelShader.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#ifdef DISTRHO_OS_WINDOWS
# include <windows.h>
#endif

class GlPanel {
public:
    static constexpr int kSegs = 40, kRows = 4, kScales = 5, kWidth = 1024;
    static constexpr float rowY[kRows] = {48, 88, 128, 142}, rowH[kRows] = {16, 16, 10, 10};
    static bool isRed(int row, int seg) { return row >= 2 || seg >= 34; }
    struct State { float seg[kRows][kSegs] = {}, digit[21] = {}, fader = 200, peak = 0, asym = 0, sat = 0, time = 0; };

    // Devolve false se o driver nao tem shaders; quem chama desenha a versao simples.
    bool draw(const State& s, uint w, uint h, float ox, float oy, float k) {
        if (!tried) { tried = true; ok = init(); }
        if (!ok) return false;
        profiles(s);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glDisable(GL_BLEND); glDisable(GL_SCISSOR_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        gl.UseProgram(prog); gl.ActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0); glPixelStorei(GL_UNPACK_SKIP_ROWS, 0); glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kWidth, kRows * kScales, GL_RGBA, GL_UNSIGNED_SHORT, pixels.data());
        gl.Uniform1i(u[0], 0); gl.Uniform3f(u[1], ox, h - oy, k); gl.Uniform1f(u[2], s.fader);
        gl.Uniform4f(u[3], s.asym, s.peak, s.sat, s.time); gl.Uniform1fv(u[4], 21, s.digit);
        gl.Uniform1fv(u[5], kRows, rowY); gl.Uniform1fv(u[6], kRows, rowH);
        (void)w;
        glBegin(GL_TRIANGLES); glVertex2f(-1, -1); glVertex2f(3, -1); glVertex2f(-1, 3); glEnd();
        gl.UseProgram(0); glBindTexture(GL_TEXTURE_2D, 0);
        glPopAttrib();
        return true;
    }

private:
    struct Fn {
        PFNGLCREATESHADERPROC CreateShader; PFNGLSHADERSOURCEPROC ShaderSource; PFNGLCOMPILESHADERPROC CompileShader; PFNGLGETSHADERIVPROC GetShaderiv;
        PFNGLGETSHADERINFOLOGPROC GetShaderInfoLog; PFNGLCREATEPROGRAMPROC CreateProgram; PFNGLATTACHSHADERPROC AttachShader; PFNGLLINKPROGRAMPROC LinkProgram;
        PFNGLGETPROGRAMIVPROC GetProgramiv; PFNGLUSEPROGRAMPROC UseProgram; PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation; PFNGLUNIFORM1IPROC Uniform1i;
        PFNGLUNIFORM1FPROC Uniform1f; PFNGLUNIFORM3FPROC Uniform3f; PFNGLUNIFORM4FPROC Uniform4f; PFNGLUNIFORM1FVPROC Uniform1fv; PFNGLACTIVETEXTUREPROC ActiveTexture;
    } gl = {};

    bool load() {
#ifdef DISTRHO_OS_WINDOWS
# define PORTADORA_GL(n) { const PROC p = wglGetProcAddress("gl" #n); gl.n = reinterpret_cast<decltype(gl.n)>(reinterpret_cast<void*>(p)); if (!gl.n) return false; }
#else
# define PORTADORA_GL(n) gl.n = gl##n;
#endif
        PORTADORA_GL(CreateShader) PORTADORA_GL(ShaderSource) PORTADORA_GL(CompileShader) PORTADORA_GL(GetShaderiv) PORTADORA_GL(GetShaderInfoLog)
        PORTADORA_GL(CreateProgram) PORTADORA_GL(AttachShader) PORTADORA_GL(LinkProgram) PORTADORA_GL(GetProgramiv) PORTADORA_GL(UseProgram)
        PORTADORA_GL(GetUniformLocation) PORTADORA_GL(Uniform1i) PORTADORA_GL(Uniform1f) PORTADORA_GL(Uniform3f) PORTADORA_GL(Uniform4f) PORTADORA_GL(Uniform1fv) PORTADORA_GL(ActiveTexture)
#undef PORTADORA_GL
        return true;
    }
    GLuint compile(GLenum type, const char* src) {
        const GLuint s = gl.CreateShader(type); gl.ShaderSource(s, 1, &src, nullptr); gl.CompileShader(s);
        GLint good = 0; gl.GetShaderiv(s, GL_COMPILE_STATUS, &good);
        if (!good) { char log[1024] = {}; gl.GetShaderInfoLog(s, sizeof log, nullptr, log); std::fprintf(stderr, "Portadora, shader: %s\n", log); return 0; }
        return s;
    }
    bool init() {
        if (!load()) return false;
        const GLuint v = compile(GL_VERTEX_SHADER, kPanelVertex), f = compile(GL_FRAGMENT_SHADER, kPanelFragment);
        if (!v || !f) return false;
        prog = gl.CreateProgram(); gl.AttachShader(prog, v); gl.AttachShader(prog, f); gl.LinkProgram(prog);
        GLint good = 0; gl.GetProgramiv(prog, GL_LINK_STATUS, &good); if (!good) return false;
        static const char* const names[7] = {"prof", "view", "fader", "lamps", "digits", "rowsY", "rowsH"};
        for (int i = 0; i < 7; ++i) u[i] = gl.GetUniformLocation(prog, names[i]);
        pixels.assign(kWidth * kRows * kScales * 4, 0);
        glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16, kWidth, kRows * kScales, 0, GL_RGBA, GL_UNSIGNED_SHORT, pixels.data());
        // um segmento desfocado, por escala: integral da gaussiana ao longo da largura dele
        static const float sigma[kScales] = {0.7f, 2.5f, 9.f, 32.f, 100.f};
        kernel.resize(kScales * kSegs * kWidth);
        for (int s = 0; s < kScales; ++s) for (int i = 0; i < kSegs; ++i) for (int x = 0; x < kWidth; ++x) {
            const float px = (x + 0.5f) * 980.f / kWidth, a = 104.f + 12 * i, q = sigma[s] * 1.41421356f;
            kernel[(s * kSegs + i) * kWidth + x] = 0.5f * (std::erf((px - a) / q) - std::erf((px - a - 9.6f) / q));
        }
        return true;
    }
    void profiles(const State& st) {
        for (int r = 0; r < kRows; ++r) for (int s = 0; s < kScales; ++s) {
            float acc[2][kWidth] = {};
            for (int i = 0; i < kSegs; ++i) {
                const float v = st.seg[r][i]; if (v <= 0) continue;
                const float* k = &kernel[(s * kSegs + i) * kWidth]; float* a = acc[isRed(r, i)];
                for (int x = 0; x < kWidth; ++x) a[x] += v * k[x];
            }
            uint16_t* o = &pixels[(r * kScales + s) * kWidth * 4];
            for (int x = 0; x < kWidth; ++x) for (int c = 0; c < 2; ++c) o[x * 4 + c] = (uint16_t)(std::min(acc[c][x] * 0.25f, 1.f) * 65535.f);
        }
    }
    bool tried = false, ok = false; GLuint prog = 0, tex = 0; GLint u[7] = {};
    std::vector<uint16_t> pixels; std::vector<float> kernel;
};
constexpr float GlPanel::rowY[]; constexpr float GlPanel::rowH[];
