#define GL_GLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <cstdio>
#include <cmath>
#include <vector>

struct V2 { float x, y; };

struct DrawVert {
    float x, y;
    float r, g, b, a;
};

static EGLDisplay g_dpy = EGL_NO_DISPLAY;
static EGLContext g_ctx = EGL_NO_CONTEXT;
static EGLSurface g_surf = EGL_NO_SURFACE;
static GLuint g_prog = 0;
static GLuint g_vbo = 0;
static GLuint g_vao = 0;
static int g_vp_w = 0, g_vp_h = 0;
static std::vector<DrawVert> g_verts;

static const char* kVS =
    "#version 300 es\n"
    "layout(location=0) in vec2 aPos;\n"
    "layout(location=1) in vec4 aCol;\n"
    "out vec4 vCol;\n"
    "uniform vec2 uViewport;\n"
    "void main(){\n"
    "  vec2 ndc = vec2(aPos.x / uViewport.x * 2.0 - 1.0,\n"
    "                 1.0 - aPos.y / uViewport.y * 2.0);\n"
    "  gl_Position = vec4(ndc, 0.0, 1.0);\n"
    "  vCol = aCol;\n"
    "}\n";

static const char* kFS =
    "#version 300 es\n"
    "precision mediump float;\n"
    "in vec4 vCol;\n"
    "out vec4 frag;\n"
    "void main(){ frag = vCol; }\n";

static GLuint Compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512] = {0};
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        __android_log_print(6, "pe_snow", "shader fail: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

bool OverlayInit(void* native_window) {
    g_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (g_dpy == EGL_NO_DISPLAY) return false;
    EGLint maj, min;
    eglInitialize(g_dpy, &maj, &min);
    const EGLint cfg_attr[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig cfg;
    EGLint num = 0;
    eglChooseConfig(g_dpy, cfg_attr, &cfg, 1, &num);
    if (num < 1) return false;
    g_surf = eglCreateWindowSurface(g_dpy, cfg, (EGLNativeWindowType)native_window, nullptr);
    const EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    g_ctx = eglCreateContext(g_dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (eglMakeCurrent(g_dpy, g_surf, g_surf, g_ctx) != EGL_TRUE) return false;

    GLuint vs = Compile(GL_VERTEX_SHADER, kVS);
    GLuint fs = Compile(GL_FRAGMENT_SHADER, kFS);
    if (!vs || !fs) return false;
    g_prog = glCreateProgram();
    glAttachShader(g_prog, vs);
    glAttachShader(g_prog, fs);
    glLinkProgram(g_prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(g_prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512] = {0};
        glGetProgramInfoLog(g_prog, sizeof(log), nullptr, log);
        __android_log_print(6, "pe_snow", "link fail: %s", log);
        g_prog = 0;
        return false;
    }
    glGenVertexArrays(1, &g_vao);
    glGenBuffers(1, &g_vbo);
    glBindVertexArray(g_vao);
    glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(DrawVert), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(DrawVert), (void*)8);
    glBindVertexArray(0);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    return true;
}

void OverlayBeginFrame(int w, int h) {
    g_vp_w = w;
    g_vp_h = h;
    g_verts.clear();
    glViewport(0, 0, w, h);
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClear(GL_COLOR_BUFFER_BIT);
}

static inline void Push(float x, float y, float r, float g, float b, float a) {
    g_verts.push_back({x, y, r, g, b, a});
}

void OverlayAddLine(float x1, float y1, float x2, float y2,
                    float r, float g, float b, float a, float thick) {
    float dx = x2 - x1, dy = y2 - y1;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-4f) return;
    float nx = -dy / len * (thick * 0.5f);
    float ny =  dx / len * (thick * 0.5f);
    Push(x1 + nx, y1 + ny, r, g, b, a);
    Push(x1 - nx, y1 - ny, r, g, b, a);
    Push(x2 + nx, y2 + ny, r, g, b, a);

    Push(x2 + nx, y2 + ny, r, g, b, a);
    Push(x1 - nx, y1 - ny, r, g, b, a);
    Push(x2 - nx, y2 - ny, r, g, b, a);
}

void OverlayAddRect(float x, float y, float w, float h,
                    float r, float g, float b, float a, float thick) {
    OverlayAddLine(x,     y,     x + w, y,     r, g, b, a, thick);
    OverlayAddLine(x + w, y,     x + w, y + h, r, g, b, a, thick);
    OverlayAddLine(x + w, y + h, x,     y + h, r, g, b, a, thick);
    OverlayAddLine(x,     y + h, x,     y,     r, g, b, a, thick);
}

void OverlayAddBox(float x, float y, float w, float h,
                   float r, float g, float b, float a, float thick) {
    OverlayAddRect(x, y, w, h, r, g, b, a, thick);
}

void OverlayEndFrame() {
    if (!g_prog || g_verts.empty()) {
        eglSwapBuffers(g_dpy, g_surf);
        return;
    }
    glUseProgram(g_prog);
    glUniform2f(glGetUniformLocation(g_prog, "uViewport"), (float)g_vp_w, (float)g_vp_h);
    glBindVertexArray(g_vao);
    glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
    glBufferData(GL_ARRAY_BUFFER, g_verts.size() * sizeof(DrawVert),
                 g_verts.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)g_verts.size());
    glBindVertexArray(0);
    glUseProgram(0);
    eglSwapBuffers(g_dpy, g_surf);
}

void OverlayDrawRect(float x, float y, float w, float h, float r, float g, float b) {
    OverlayBeginFrame(g_vp_w ? g_vp_w : 1920, g_vp_h ? g_vp_h : 1080);
    OverlayAddRect(x, y, w, h, r, g, b, 1.f, 1.5f);
    OverlayEndFrame();
}

void OverlayShutdown() {
    if (g_vbo) glDeleteBuffers(1, &g_vbo);
    if (g_vao) glDeleteVertexArrays(1, &g_vao);
    if (g_prog) glDeleteProgram(g_prog);
    if (g_dpy != EGL_NO_DISPLAY) {
        eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        eglDestroySurface(g_dpy, g_surf);
        eglDestroyContext(g_dpy, g_ctx);
        eglTerminate(g_dpy);
    }
}
