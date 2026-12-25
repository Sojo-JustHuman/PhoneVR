// PhoneVR Hands: Dönüşsel zaman bükme (rotational timewarp / reprojection).
//
// Sorun: Bilgisayardan gelen her kare, kafanın ~100+ ms önceki yönüne göre çizilmiştir.
// Kare olduğu gibi gösterilirse kafa hareketi gecikmeli ve takılarak hissedilir.
//
// Çözüm: Ekrana her çizimde, son gelen kareyi kafanın ŞU ANKİ yönüne göre yeniden
// yansıtıyoruz. Her çıkış pikseli için:
//   1. Şu anki göz uzayında bakış yönü d_simdi (o pikselin FOV'daki yeri)
//   2. Bu yönü karenin çizildiği göz uzayına çevir: d_kare = R_kare^-1 * R_simdi * d_simdi
//   3. d_kare'yi karenin FOV'una yansıt ve oradan oku. Kare dışına düşerse kenar
//      uzatılıp karartılır.
// Kareler ekrandan daha geniş bir FOV ile istenir (bkz. OVERSCAN, alvr_main.cpp); bu pay
// hızlı dönüşlerde boşluğa bakmayı geciktirir.
// Sadece dönüşü düzeltir (telefon zaten sadece dönüş takip ediyor), bu da en çok
// hissedilen gecikmeyi ortadan kaldırır.

#pragma once

#include "alvr_client_core.h"
#include "utils.h"
#include <GLES3/gl3.h>
#include <cmath>

class Timewarp {
  public:
    bool ready() const { return program_ != 0 && fbo_ != 0; }
    GLuint output(int eye) const { return targets_[eye]; }

    // GL bağlamı yeniden oluşturulduğunda eski kimlikler geçersizdir; silmeden unut.
    void contextLost() {
        program_ = 0;
        fbo_ = 0;
        targets_[0] = targets_[1] = 0;
        width_ = height_ = 0;
    }

    // Akış başladığında iki hedef doku oluşturur. Boyut EKRANIN göz başına boyutu olmalı:
    // akış boyutu (örn. 2144x2144) ekrandan çok büyük olabilir ve GPU'yu boşuna yorar.
    bool start(uint32_t width, uint32_t height) {
        if (program_ == 0 && !buildProgram())
            return false;
        destroyTargets();
        width_ = width;
        height_ = height;
        glGenTextures(2, targets_);
        for (GLuint tex : targets_) {
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D,
                         0,
                         GL_RGB,
                         (GLsizei) width,
                         (GLsizei) height,
                         0,
                         GL_RGB,
                         GL_UNSIGNED_BYTE,
                         nullptr);
        }
        glGenFramebuffers(1, &fbo_);
        info("Timewarp: started %ux%u", width, height);
        return true;
    }

    void destroyTargets() {
        if (targets_[0] != 0)
            glDeleteTextures(2, targets_);
        if (fbo_ != 0)
            glDeleteFramebuffers(1, &fbo_);
        targets_[0] = targets_[1] = 0;
        fbo_ = 0;
    }

    // Bir gözün akış dokusunu, şu anki kafa yönüne göre hedef dokuya yeniden yansıtır.
    void render(int eye,
                GLuint source,
                AlvrQuat frameOrientation,
                AlvrFov frameFov,
                AlvrQuat nowOrientation,
                AlvrFov nowFov) {
        // q_rel = q_kare^-1 * q_simdi  (şu anki göz uzayı -> karenin göz uzayı)
        AlvrQuat inv = {-frameOrientation.x, -frameOrientation.y, -frameOrientation.z,
                        frameOrientation.w};
        AlvrQuat rel = mul(inv, nowOrientation);
        float m[9];
        toMatrixColumnMajor(rel, m);

        glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, targets_[eye], 0);
        glViewport(0, 0, (GLsizei) width_, (GLsizei) height_);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);

        glUseProgram(program_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, source);
        glUniform1i(uTex_, 0);
        glUniformMatrix3fv(uM_, 1, GL_FALSE, m);
        glUniform4f(uNowTan_,
                    tanf(nowFov.left),
                    tanf(nowFov.right),
                    tanf(nowFov.down),
                    tanf(nowFov.up));
        glUniform4f(uFrameTan_,
                    tanf(frameFov.left),
                    tanf(frameFov.right),
                    tanf(frameFov.down),
                    tanf(frameFov.up));
        glDrawArrays(GL_TRIANGLES, 0, 3);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glUseProgram(0);
    }

  private:
    GLuint program_ = 0;
    GLuint fbo_ = 0;
    GLuint targets_[2] = {0, 0};
    uint32_t width_ = 0, height_ = 0;
    GLint uTex_ = -1, uM_ = -1, uNowTan_ = -1, uFrameTan_ = -1;

    static AlvrQuat mul(AlvrQuat a, AlvrQuat b) {
        return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
                a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
                a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
    }

    static void toMatrixColumnMajor(AlvrQuat q, float m[9]) {
        float x = q.x, y = q.y, z = q.z, w = q.w;
        // sütun 0
        m[0] = 1 - 2 * (y * y + z * z);
        m[1] = 2 * (x * y + z * w);
        m[2] = 2 * (x * z - y * w);
        // sütun 1
        m[3] = 2 * (x * y - z * w);
        m[4] = 1 - 2 * (x * x + z * z);
        m[5] = 2 * (y * z + x * w);
        // sütun 2
        m[6] = 2 * (x * z + y * w);
        m[7] = 2 * (y * z - x * w);
        m[8] = 1 - 2 * (x * x + y * y);
    }

    static GLuint compile(GLenum type, const char *src) {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char msg[1024];
            glGetShaderInfoLog(s, sizeof(msg), nullptr, msg);
            error("Timewarp: shader compile failed: %s", msg);
            glDeleteShader(s);
            return 0;
        }
        return s;
    }

    bool buildProgram() {
        // Tek üçgenle tüm ekranı kaplayan, vertex verisi gerektirmeyen çizim.
        static const char *VS = R"(#version 300 es
out vec2 uv;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    uv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";
        static const char *FS = R"(#version 300 es
precision highp float;
in vec2 uv;
out vec4 color;
uniform sampler2D tex;
uniform mat3 M;          // şu anki göz yönü -> karenin göz yönü
uniform vec4 nowTan;     // sol, sağ, alt, üst FOV tanjantları (sol/alt negatif)
uniform vec4 frameTan;
void main() {
    vec3 d = vec3(mix(nowTan.x, nowTan.y, uv.x), mix(nowTan.z, nowTan.w, uv.y), -1.0);
    vec3 f = M * d;
    if (f.z > -1e-4) { color = vec4(0.0, 0.0, 0.0, 1.0); return; }
    vec2 t = f.xy / -f.z;
    vec2 st = vec2((t.x - frameTan.x) / (frameTan.y - frameTan.x),
                   (t.y - frameTan.z) / (frameTan.w - frameTan.z));
    // Kare dışına taşan yerler: simsiyah boşluk yerine kenarı uzatıp yumuşakça karart.
    vec2 inside = clamp(st, vec2(0.002), vec2(0.998));
    float outside = length(st - inside);
    float fade = 1.0 - smoothstep(0.0, 0.35, outside);
    color = vec4(texture(tex, inside).rgb * fade, 1.0);
}
)";
        GLuint vs = compile(GL_VERTEX_SHADER, VS);
        GLuint fs = compile(GL_FRAGMENT_SHADER, FS);
        if (!vs || !fs)
            return false;
        GLuint p = glCreateProgram();
        glAttachShader(p, vs);
        glAttachShader(p, fs);
        glLinkProgram(p);
        glDeleteShader(vs);
        glDeleteShader(fs);
        GLint ok = 0;
        glGetProgramiv(p, GL_LINK_STATUS, &ok);
        if (!ok) {
            char msg[1024];
            glGetProgramInfoLog(p, sizeof(msg), nullptr, msg);
            error("Timewarp: program link failed: %s", msg);
            glDeleteProgram(p);
            return false;
        }
        program_ = p;
        uTex_ = glGetUniformLocation(p, "tex");
        uM_ = glGetUniformLocation(p, "M");
        uNowTan_ = glGetUniformLocation(p, "nowTan");
        uFrameTan_ = glGetUniformLocation(p, "frameTan");
        info("Timewarp: program ready");
        return true;
    }
};
