#define GL_GLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/glcorearb.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

constexpr int W = 1920, H = 1080;
std::string read(const char* file)
{
    std::ifstream in(file);
    if (!in)
        throw std::runtime_error(file);
    return { std::istreambuf_iterator<char>(in), { } };
}
std::string shader(const std::string& text, const char* name)
{
    const auto literal = text.find("R\"GLSL(", text.find(name));
    if (literal == std::string::npos)
        throw std::runtime_error(std::string("Missing shader ") + name);
    const auto start = literal + 7;
    const auto end = text.find(")GLSL", start);
    if (end == std::string::npos)
        throw std::runtime_error("Unterminated shader");
    return text.substr(start, end - start);
}
GLuint compile(GLenum type, const std::string& src)
{
    GLuint id = glCreateShader(type);
    const char* ptr = src.c_str();
    glShaderSource(id, 1, &ptr, nullptr);
    glCompileShader(id);
    GLint ok;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(id, sizeof log, nullptr, log);
        throw std::runtime_error(log);
    }
    return id;
}

GLuint program(const std::string& src)
{
    auto id = glCreateProgram();
    glAttachShader(id, compile(GL_VERTEX_SHADER, shader(read("src/xmbrendereritem.cpp"), "kBgVertex")));
    glAttachShader(id, compile(GL_FRAGMENT_SHADER, shader(src, "*integrate")));
    glLinkProgram(id);
    GLint ok;
    glGetProgramiv(id, GL_LINK_STATUS, &ok);
    if (!ok)
        throw std::runtime_error("Link failed");
    return id;
}
void configureScene(GLuint p, int count, int detail, float spacing)
{
    glUseProgram(p);
    auto setInt = [&](const char* n, int v) { glUniform1i(glGetUniformLocation(p, n), v); };
    auto setVec2 = [&](const char* n, float x, float y) { glUniform2f(glGetUniformLocation(p, n), x, y); };
    const double scale = std::array { .25, .34, .44 }[detail] * std::min(1.0, std::sqrt(4.0 / count));
    glViewport(0, 0, int(std::round(W * scale)), int(std::round(H * scale)));
    setInt("uFogNoise", 0);
    setInt("uStreamCount", count);
    setInt("uFogDetail", detail);
    for (auto n : { "uViewportSizePx", "uVirtualSizePx", "uReferenceSizePx" })
        setVec2(n, W, H);
    setVec2("uPointer", W * .42f, H * .55f);
    setVec2("uFlow", 5, 2);
    glUniform1f(glGetUniformLocation(p, "uInteractionRadius"), 1.2f);
    float shape[36] { }, primary[27] { }, secondary[27] { }, motion[18] { };
    for (int s = 0; s < count; ++s) {
        shape[s * 4] = .9f + .1f * (s % 4);
        shape[s * 4 + 1] = (s - (count - 1) * .5f) * spacing;
        shape[s * 4 + 2] = .70f + .08f * (s % 3);
        shape[s * 4 + 3] = .75f + .04f * s;
        primary[s * 3] = .2f + .05f * s;
        primary[s * 3 + 1] = .42f;
        primary[s * 3 + 2] = .81f;
        secondary[s * 3] = .55f;
        secondary[s * 3 + 1] = .23f + .04f * s;
        secondary[s * 3 + 2] = .64f;
        motion[s * 2] = .95f + .06f * s;
        motion[s * 2 + 1] = s * .83f;
    }
    // Two widely separated, low-density streams at the maximum spread.
    if (count == 2) {
        float cfg[] { 1.1f, -.80f, 1.45f, .05f / std::sqrt(1.1f * 1.45f), 1.4f, .68f, 1.45f,
            .06f / std::sqrt(1.4f * 1.45f) };
        std::copy(cfg, cfg + 8, shape);
        motion[0] = motion[2] = 2.f;
        motion[1] = -2.1f;
        motion[3] = 2.1f;
    }
    glUniform4fv(glGetUniformLocation(p, "uStreamShape"), count, shape);
    glUniform3fv(glGetUniformLocation(p, "uStreamPrimary"), count, primary);
    glUniform3fv(glGetUniformLocation(p, "uStreamSecondary"), count, secondary);
    glUniform2fv(glGetUniformLocation(p, "uStreamMotion"), count, motion);
}
void draw(GLuint p, float seconds, float zoom, bool interaction)
{
    glUniform1f(glGetUniformLocation(p, "uGasTime"), seconds);
    glUniform1f(glGetUniformLocation(p, "uZoom"), zoom);
    glUniform2f(glGetUniformLocation(p, "uZoomOffset"), (1 - zoom) * W / 2, (1 - zoom) * H / 2);
    glUniform1f(glGetUniformLocation(p, "uPointerStrength"), interaction ? 1.f : 0.f);
    glUniform4f(glGetUniformLocation(p, "uCriticalSweep"), -.2f, .15f, .14f, interaction ? .6f : 0.f);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
void createContext()
{
    auto display = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
    EGLConfig cfg;
    EGLint count;
    const EGLint cfga[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE };
    const EGLint sa[] = { EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE };
    const EGLint ca[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3,
        EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE };
    if (!eglInitialize(display, nullptr, nullptr) || !eglBindAPI(EGL_OPENGL_API)
        || !eglChooseConfig(display, cfga, &cfg, 1, &count) || !count)
        throw std::runtime_error("No EGL OpenGL configuration");
    auto surface = eglCreatePbufferSurface(display, cfg, sa);
    auto context = eglCreateContext(display, cfg, EGL_NO_CONTEXT, ca);
    if (surface == EGL_NO_SURFACE || context == EGL_NO_CONTEXT
        || !eglMakeCurrent(display, surface, surface, context))
        throw std::runtime_error("Could not activate offscreen OpenGL 3.3 context");
    std::cout << glGetString(GL_RENDERER) << std::endl;
}

void createGeometryAndTextures()
{
    GLuint vao, vbo, tex, fbo;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    const float quad[] { -1, -1, 1, -1, -1, 1, 1, 1 };
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, W, H, 0, GL_RGBA, GL_FLOAT, nullptr);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Incomplete RGBA16F framebuffer");
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_3D, tex);
    std::vector<unsigned char> noise(64 * 64 * 64);
    std::mt19937 rng(0x584D4246u);
    for (auto& x : noise)
        x = static_cast<unsigned char>(rng() >> 24);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_R8, 64, 64, 64, 0, GL_RED, GL_UNSIGNED_BYTE, noise.data());
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

std::vector<float> readScene(GLuint program, int count, int detail, float zoom, float spacing, float seconds)
{
    configureScene(program, count, detail, spacing);
    draw(program, seconds, zoom, spacing > .1f);
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    std::vector<float> image(viewport[2] * viewport[3] * 4);
    glReadPixels(0, 0, viewport[2], viewport[3], GL_RGBA, GL_FLOAT, image.data());
    return image;
}

void compareImages(const std::array<GLuint, 2>& programs)
{
    int frames = 0;
    size_t differences = 0;
    float largest = 0;
    bool sawGas = false;
    for (float seconds : { 10.f + 17.f / 60.f, 123456.f })
        for (int count : { 1, 2, 3, 9 })
            for (int detail : { 0, 1, 2 })
                for (float zoom : { .4f, 1.f, 3.5f })
                    for (float spacing : { .055f, .19f }) {
                        auto before = readScene(programs[0], count, detail, zoom, spacing, seconds);
                        auto after = readScene(programs[1], count, detail, zoom, spacing, seconds);
                        sawGas |= *std::max_element(before.begin(), before.end()) > 0.0f;
                        for (size_t i = 0; i < before.size(); ++i) {
                            float delta = std::abs(before[i] - after[i]);
                            if (!std::isfinite(delta))
                                throw std::runtime_error("Non-finite color");
                            if (delta > 0) {
                                ++differences;
                                largest = std::max(largest, delta);
                            }
                        }
                        ++frames;
                    }
    std::cout << "images " << frames << " differing channels " << differences << " max delta " << largest
              << std::endl;
    if (!sawGas)
        throw std::runtime_error("All reference images are empty");
    if (largest > 0.001f)
        throw std::runtime_error("Image difference exceeds tolerance");
}

void timeScene(const std::array<GLuint, 2>& programs, int count, float spacing)
{
    const float zoom = count == 2 ? .4f : 1.f;
    constexpr int frames = 32;
    std::vector<double> times[2];
    GLuint query;
    glGenQueries(1, &query);
    for (int batch = -2; batch < 13; ++batch)
        for (int j = 0; j < 2; ++j) {
            int variant = (j + batch + 2) % 2;
            GLuint program = programs[variant];
            configureScene(program, count, 2, spacing);
            glFinish();
            glBeginQuery(GL_TIME_ELAPSED, query);
            for (int frame = 0; frame < frames; ++frame)
                draw(program, 10 + frame / 60.f, zoom, false);
            glEndQuery(GL_TIME_ELAPSED);
            GLuint64 ns;
            glGetQueryObjectui64v(query, GL_QUERY_RESULT, &ns);
            if (batch >= 0)
                times[variant].push_back(ns / (frames * 1e6));
        }
    glDeleteQueries(1, &query);
    std::cout << count << " streams, zoom " << zoom << ", spacing " << spacing;
    for (auto& series : times) {
        std::sort(series.begin(), series.end());
        std::cout << " | " << series[series.size() / 2] << " ms [" << series.front() << ", " << series.back()
                  << "]";
    }
    std::cout << std::endl;
}

int main(int argc, char** argv)
try {
    if (argc != 3) {
        std::cerr << "Usage from repository root: nebula-gpu BEFORE_HEADER AFTER_HEADER\n";
        return 1;
    }
    createContext();
    createGeometryAndTextures();
    std::array programs { program(read(argv[1])), program(read(argv[2])) };
    compareImages(programs);
    for (int count : { 1, 2, 3, 9 })
        for (float spacing : { .055f, .19f }) {
            if (count > 2 || spacing < .1f)
                timeScene(programs, count, spacing);
        }
    if (glGetError() != GL_NO_ERROR)
        throw std::runtime_error("OpenGL error");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
