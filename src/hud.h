#ifndef HUD_H
#define HUD_H

// Header-only OpenGL 3.3+ immediate-mode HUD. C++17, GLAD, GLFW and GLM.
// Call init() with a current GL context; cleanup() before destroying it.
// Existing drawText()/drawRect() calls still work without beginFrame().
#include <glad/glad.h>
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

class HudRenderer {
public:
    enum class DragCursorMode { Auto, Wrap, Disabled };

    struct Style {
        glm::vec4 text{0.91f, 0.94f, 0.98f, 1.0f};
        glm::vec4 muted{0.62f, 0.68f, 0.76f, 1.0f};
        glm::vec4 panel{0.075f, 0.09f, 0.115f, 0.98f};
        glm::vec4 field{0.13f, 0.16f, 0.20f, 1.0f};
        glm::vec4 hover{0.18f, 0.22f, 0.27f, 1.0f};
        glm::vec4 border{0.27f, 0.32f, 0.38f, 1.0f};
        glm::vec4 accent{0.32f, 0.72f, 0.98f, 1.0f};
        float textScale = 1.25f;
    } style;

    static constexpr float sliderHeight = 46.0f;
    static constexpr float dragHeight = 30.0f;
    static float colorPickerHeight(float width = 280.0f) {
        return svHeight(width) + 142.0f;
    }

    HudRenderer() = default;
    HudRenderer(const HudRenderer&) = delete;
    HudRenderer& operator=(const HudRenderer&) = delete;

private:
    GLuint vao = 0, vbo = 0, fontTex = 0, shaderProgram = 0;
    GLint projLoc = -1;
    bool initialized = false, frameOpen = false;
    GLFWwindow* window = nullptr;
    int screenW = 0, screenH = 0, fbW = 0, fbH = 0;
    double mx = 0, my = 0;
    bool down = false, wasDown = false, pressed = false, released = false;
    bool hovered = false, hoverLast = false, pressConsumed = false;
    bool pointerAvailable = false;
    DragCursorMode dragCursorMode = DragCursorMode::Auto;
    bool cursorCaptured = false;
    int previousCursorMode = GLFW_CURSOR_NORMAL;

    struct Rect {
        float x, y, w, h;
        bool contains(double px, double py) const {
            return px >= x && px <= x+w && py >= y && py <= y+h;
        }
    };
    struct Vertex {
        float x, y, u, v, r, g, b, a, mode;
    };
    std::vector<Vertex> vertices;

    enum class Part { None, Slider, Drag, Hue, SV, Alpha };
    std::string activeId;
    Part activePart = Part::None;
    bool activeSeen = false;
    bool dragging = false;
    double pressX = 0, lastX = 0, dragAccumulator = 0;

    struct KeyEvent { int key, mods; char ch; };
    std::vector<KeyEvent> keyEvents;
    std::string editId, editBuffer, pendingId;
    Rect editRect{};
    size_t caret = 0, anchor = 0;
    bool editSeen = false;
    double pendingValue = 0;

    struct ColorMemory {
        float h = 0, s = 0;
        glm::vec3 last{0.0f};
        bool initialized = false;
    };
    std::unordered_map<std::string, ColorMemory> colors;

    // 8x8 bitmap glyphs for ASCII 32 (' ') through 122 ('z')
    static const uint8_t* getGlyph(char c) {
        static const uint8_t empty[8] = {0,0,0,0,0,0,0,0};
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A'); // uppercase glyphs

        switch (c) {
            case ' ': { static const uint8_t g[8]={0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}; return g; }
            case '!': { static const uint8_t g[8]={0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00}; return g; }
            case '(': { static const uint8_t g[8]={0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00}; return g; }
            case ')': { static const uint8_t g[8]={0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00}; return g; }
            case '+': { static const uint8_t g[8]={0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00}; return g; }
            case '-': { static const uint8_t g[8]={0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00}; return g; }
            case '.': { static const uint8_t g[8]={0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}; return g; }
            case '/': { static const uint8_t g[8]={0x06,0x0C,0x18,0x30,0x60,0x40,0x00,0x00}; return g; }
            case ':': { static const uint8_t g[8]={0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00}; return g; }
            case '[': { static const uint8_t g[8]={0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00}; return g; }
            case ']': { static const uint8_t g[8]={0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00}; return g; }
            case '|': { static const uint8_t g[8]={0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00}; return g; }
            case '0': { static const uint8_t g[8]={0x3C,0x66,0x6E,0x76,0x66,0x66,0x3C,0x00}; return g; }
            case '1': { static const uint8_t g[8]={0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00}; return g; }
            case '2': { static const uint8_t g[8]={0x3C,0x66,0x06,0x0C,0x18,0x30,0x7E,0x00}; return g; }
            case '3': { static const uint8_t g[8]={0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00}; return g; }
            case '4': { static const uint8_t g[8]={0x0C,0x1C,0x3C,0x6C,0x7E,0x0C,0x0C,0x00}; return g; }
            case '5': { static const uint8_t g[8]={0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00}; return g; }
            case '6': { static const uint8_t g[8]={0x1C,0x30,0x60,0x7C,0x66,0x66,0x3C,0x00}; return g; }
            case '7': { static const uint8_t g[8]={0x7E,0x66,0x06,0x0C,0x18,0x18,0x18,0x00}; return g; }
            case '8': { static const uint8_t g[8]={0x3C,0x66,0x66,0x3C,0x66,0x66,0x3C,0x00}; return g; }
            case '9': { static const uint8_t g[8]={0x3C,0x66,0x66,0x3E,0x06,0x0C,0x38,0x00}; return g; }
            case 'A': { static const uint8_t g[8]={0x18,0x3C,0x66,0x66,0x7E,0x66,0x66,0x00}; return g; }
            case 'B': { static const uint8_t g[8]={0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0x00}; return g; }
            case 'C': { static const uint8_t g[8]={0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0x00}; return g; }
            case 'D': { static const uint8_t g[8]={0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00}; return g; }
            case 'E': { static const uint8_t g[8]={0x7E,0x60,0x60,0x78,0x60,0x60,0x7E,0x00}; return g; }
            case 'F': { static const uint8_t g[8]={0x7E,0x60,0x60,0x78,0x60,0x60,0x60,0x00}; return g; }
            case 'G': { static const uint8_t g[8]={0x3C,0x66,0x60,0x6E,0x66,0x66,0x3E,0x00}; return g; }
            case 'H': { static const uint8_t g[8]={0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00}; return g; }
            case 'I': { static const uint8_t g[8]={0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}; return g; }
            case 'J': { static const uint8_t g[8]={0x1E,0x0C,0x0C,0x0C,0x0C,0x6C,0x38,0x00}; return g; }
            case 'K': { static const uint8_t g[8]={0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x00}; return g; }
            case 'L': { static const uint8_t g[8]={0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00}; return g; }
            case 'M': { static const uint8_t g[8]={0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00}; return g; }
            case 'N': { static const uint8_t g[8]={0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00}; return g; }
            case 'O': { static const uint8_t g[8]={0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}; return g; }
            case 'P': { static const uint8_t g[8]={0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00}; return g; }
            case 'Q': { static const uint8_t g[8]={0x3C,0x66,0x66,0x66,0x6A,0x6C,0x36,0x00}; return g; }
            case 'R': { static const uint8_t g[8]={0x7C,0x66,0x66,0x7C,0x6C,0x66,0x66,0x00}; return g; }
            case 'S': { static const uint8_t g[8]={0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0x00}; return g; }
            case 'T': { static const uint8_t g[8]={0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00}; return g; }
            case 'U': { static const uint8_t g[8]={0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}; return g; }
            case 'V': { static const uint8_t g[8]={0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00}; return g; }
            case 'W': { static const uint8_t g[8]={0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00}; return g; }
            case 'X': { static const uint8_t g[8]={0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0x00}; return g; }
            case 'Y': { static const uint8_t g[8]={0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00}; return g; }
            case 'Z': { static const uint8_t g[8]={0x7E,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00}; return g; }
            case ',': { static const uint8_t g[8]={0,0,0,0,0,0x18,0x18,0x30}; return g; }
            case '_': { static const uint8_t g[8]={0,0,0,0,0,0,0x7E,0}; return g; }
            case '%': { static const uint8_t g[8]={0x62,0x64,0x08,0x10,0x20,0x46,0x86,0}; return g; }
            case '=': { static const uint8_t g[8]={0,0,0x7E,0,0x7E,0,0,0}; return g; }
            default:  return empty;
        }
    }


    static float saturate(float x) { return std::isfinite(x) ? std::clamp(x, 0.0f, 1.0f) : 0.0f; }
    static std::string visibleLabel(const std::string& id) {
        return id.substr(0, id.find("##"));
    }
    static float svHeight(float w) { return std::clamp(w * 0.56f, 104.0f, 184.0f); }
    static glm::vec3 hsvToRgb(float h, float s, float v) {
        h -= std::floor(h);
        float f = h * 6.0f;
        int i = static_cast<int>(f);
        f -= i;
        float p = v*(1-s), q = v*(1-s*f), t = v*(1-s*(1-f));
        switch (i % 6) {
            case 0: return {v,t,p}; case 1: return {q,v,p};
            case 2: return {p,v,t}; case 3: return {p,q,v};
            case 4: return {t,p,v}; default: return {v,p,q};
        }
    }
    static glm::vec3 rgbToHsv(glm::vec3 c, float rememberedHue, float rememberedSat) {
        float v = std::max({c.r,c.g,c.b});
        float d = v - std::min({c.r,c.g,c.b});
        float s = v > 0.0f ? d/v : rememberedSat;
        float h = rememberedHue;
        if (d > 0.000001f) {
            if (v == c.r) h = (c.g-c.b)/d;
            else if (v == c.g) h = 2+(c.b-c.r)/d;
            else h = 4+(c.r-c.g)/d;
            h /= 6;
            h -= std::floor(h);
        }
        return {h,s,v};
    }

    static GLuint compile(GLenum type, const char* source) {
        GLuint shader = glCreateShader(type);
        glShaderSource(shader,1,&source,nullptr);
        glCompileShader(shader);
        GLint ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            GLint n = 0;
            glGetShaderiv(shader,GL_INFO_LOG_LENGTH,&n);
            std::vector<char> log(static_cast<size_t>(std::max(1,n)), 0);
            glGetShaderInfoLog(shader,n,nullptr,log.data());
            glDeleteShader(shader);
            throw std::runtime_error(std::string("HUD shader: ") + log.data());
        }
        return shader;
    }

    void vertex(float x,float y,float u,float v,glm::vec4 c,float mode = 0) {
        vertices.push_back({x,y,u,v,c.r,c.g,c.b,c.a,mode});
    }
    // Corners: top-left, top-right, bottom-right, bottom-left.
    void gradient(Rect r, glm::vec4 tl, glm::vec4 tr, glm::vec4 br, glm::vec4 bl) {
        if (r.w <= 0 || r.h <= 0) return;
        vertex(r.x,r.y,0,0,tl); vertex(r.x,r.y+r.h,0,1,bl);
        vertex(r.x+r.w,r.y+r.h,1,1,br);
        vertex(r.x,r.y,0,0,tl); vertex(r.x+r.w,r.y+r.h,1,1,br);
        vertex(r.x+r.w,r.y,1,0,tr);
    }
    void rect(Rect r, glm::vec4 c) { gradient(r,c,c,c,c); }
    void border(Rect r, glm::vec4 c, float t = 1.0f) {
        rect({r.x,r.y,r.w,t},c);
        rect({r.x,r.y+r.h-t,r.w,t},c);
        rect({r.x,r.y+t,t,r.h-2*t},c);
        rect({r.x+r.w-t,r.y+t,t,r.h-2*t},c);
    }
    void circle(float x,float y,float radius,glm::vec4 c) {
        constexpr int n=32;
        constexpr float tau=6.28318530718f;
        for (int i=0;i<n;++i) {
            float a=tau*i/n,b=tau*(i+1)/n;
            vertex(x,y,0,0,c);
            vertex(x+radius*std::cos(a),y+radius*std::sin(a),0,0,c);
            vertex(x+radius*std::cos(b),y+radius*std::sin(b),0,0,c);
        }
    }
    void knob(float x,float y,float r,glm::vec4 c) {
        circle(x,y,r+1.5f,glm::vec4(0.045f,0.055f,0.075f,1));
        circle(x,y,r,c);
    }
    void checker(Rect r,float tile=8.0f) {
        int row=0;
        for(float y=0;y<r.h;y+=tile,++row) {
            int col=0;
            for(float x=0;x<r.w;x+=tile,++col) {
                float c=((row+col)%2) ? 0.42f : 0.73f;
                rect({r.x+x,r.y+y,std::min(tile,r.w-x),std::min(tile,r.h-y)},glm::vec4(c,c,c,1));
            }
        }
    }
    void label(const std::string& s,float x,float y,float sx,float sy,glm::vec4 c) {
        for (size_t i=0;i<s.size();++i) {
            int ch=static_cast<unsigned char>(s[i]);
            if(ch<32 || ch>=128) ch=32;
            float u0=(ch-32)*8/768.0f, u1=(ch-31)*8/768.0f;
            float l=x+i*9*sx, r=l+8*sx, b=y+8*sy;
            vertex(l,y,u0,0,c,1); vertex(l,b,u0,1,c,1); vertex(r,b,u1,1,c,1);
            vertex(l,y,u0,0,c,1); vertex(r,b,u1,1,c,1); vertex(r,y,u1,0,c,1);
        }
    }
    void text(const std::string& s,float x,float y,glm::vec4 c) {
        label(s,x,y,style.textScale,style.textScale,c);
    }
    float textWidth(const std::string& s) const { return s.size()*9*style.textScale; }
    float lineHeight() const { return 8*style.textScale; }
    size_t textCapacity(float width) const {
        return static_cast<size_t>(std::max(0.0f, std::floor(width/std::max(1.0f,9*style.textScale))));
    }
    void fittedText(const std::string& s,float x,float y,float width,glm::vec4 c) {
        text(s.substr(0,textCapacity(width)),x,y,c);
    }

    // Save the GL state that this renderer changes. No persistent blending,
    // depth or VAO side effects on the rest of the simulation.
    void flush(int w,int h,bool setViewport) {
        if(vertices.empty()) return;
        if(w<=0 || h<=0 || (setViewport && (fbW<=0 || fbH<=0))) {
            vertices.clear(); return;
        }
        GLint oldProgram,oldVao,oldBuffer,oldActive,oldTex,oldSampler;
        GLint blendSrcRGB,blendDstRGB,blendSrcA,blendDstA,eqRGB,eqA,poly[2],viewport[4];
        GLboolean mask[4];
        const GLenum caps[]={GL_BLEND,GL_DEPTH_TEST,GL_CULL_FACE,GL_SCISSOR_TEST,
                            GL_STENCIL_TEST,GL_RASTERIZER_DISCARD,GL_COLOR_LOGIC_OP};
        GLboolean states[sizeof(caps)/sizeof(caps[0])];
        for(size_t i=0;i<sizeof(caps)/sizeof(caps[0]);++i) states[i]=glIsEnabled(caps[i]);
        glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&oldVao);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&oldBuffer);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTex);
        glGetIntegerv(GL_SAMPLER_BINDING,&oldSampler);
        glGetIntegerv(GL_BLEND_SRC_RGB,&blendSrcRGB);
        glGetIntegerv(GL_BLEND_DST_RGB,&blendDstRGB);
        glGetIntegerv(GL_BLEND_SRC_ALPHA,&blendSrcA);
        glGetIntegerv(GL_BLEND_DST_ALPHA,&blendDstA);
        glGetIntegerv(GL_BLEND_EQUATION_RGB,&eqRGB);
        glGetIntegerv(GL_BLEND_EQUATION_ALPHA,&eqA);
        glGetIntegerv(GL_POLYGON_MODE,poly);
        glGetIntegerv(GL_VIEWPORT,viewport);
        glGetBooleanv(GL_COLOR_WRITEMASK,mask);

        glEnable(GL_BLEND);
        for(size_t i=1;i<sizeof(caps)/sizeof(caps[0]);++i) glDisable(caps[i]);
        glBlendEquationSeparate(GL_FUNC_ADD,GL_FUNC_ADD);
        glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        if(setViewport) glViewport(0,0,fbW,fbH);
        glUseProgram(shaderProgram);
        glm::mat4 proj=glm::ortho(0.0f,float(w),float(h),0.0f);
        glUniformMatrix4fv(projLoc,1,GL_FALSE,glm::value_ptr(proj));
        glBindSampler(0,0);
        glBindTexture(GL_TEXTURE_2D,fontTex);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(vertices.size()*sizeof(Vertex)),vertices.data(),GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(vertices.size()));
        vertices.clear();

        glBindVertexArray(oldVao);
        glBindBuffer(GL_ARRAY_BUFFER,oldBuffer);
        glBindTexture(GL_TEXTURE_2D,oldTex);
        glBindSampler(0,oldSampler);
        glActiveTexture(oldActive);
        glUseProgram(oldProgram);
        glBlendEquationSeparate(eqRGB,eqA);
        glBlendFuncSeparate(blendSrcRGB,blendDstRGB,blendSrcA,blendDstA);
        glColorMask(mask[0],mask[1],mask[2],mask[3]);
        glPolygonMode(GL_FRONT_AND_BACK,poly[0]);
        if(setViewport) glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        for(size_t i=0;i<sizeof(caps)/sizeof(caps[0]);++i)
            if(states[i]) glEnable(caps[i]); else glDisable(caps[i]);
    }

    bool over(Rect r) {
        bool hit=pointerAvailable && r.contains(mx,my);
        hovered|=hit;
        return hit;
    }
    bool start(const std::string& id,Part p,Rect r) {
        if(!over(r) || !pressed || pressConsumed || !activeId.empty()) return false;
        activeId=id; activePart=p; activeSeen=true; pressConsumed=true;
        return true;
    }
    bool active(const std::string& id,Part part) {
        bool a=activeId==id && activePart==part;
        activeSeen|=a;
        return a;
    }
    void releaseCursor() {
        if(cursorCaptured && window) glfwSetInputMode(window,GLFW_CURSOR,previousCursorMode);
        cursorCaptured=false;
    }
    void clearActive() {
        releaseCursor();
        activeId.clear(); activePart=Part::None; dragging=false;
    }
    bool useDisabledCursor() const {
        if(dragCursorMode==DragCursorMode::Disabled) return true;
        if(dragCursorMode==DragCursorMode::Wrap) return false;
#if GLFW_VERSION_MAJOR > 3 || (GLFW_VERSION_MAJOR == 3 && GLFW_VERSION_MINOR >= 4)
        return glfwGetPlatform() == GLFW_PLATFORM_WAYLAND;
#else
        std::string version=glfwGetVersionString();
        return version.find("Wayland")!=std::string::npos || version.find("wayland")!=std::string::npos;
#endif
    }
    void startInfiniteDrag() {
        if(useDisabledCursor()) {
            previousCursorMode=glfwGetInputMode(window,GLFW_CURSOR);
            glfwSetInputMode(window,GLFW_CURSOR,GLFW_CURSOR_DISABLED);
            cursorCaptured=true;
            // The virtual cursor may be rebased by the platform on capture.
            glfwGetCursorPos(window,&lastX,&my);
            mx=lastX;
        }
    }
    void wrapCursor() {
        if(cursorCaptured || screenW<12 || screenH<4 || !down) return;
        const double margin=2.0;
        double target=mx;
        if(mx<=margin) target=screenW-margin-2;
        else if(mx>=screenW-margin-1) target=margin+1;
        else return;
        double y=std::clamp(my,1.0,double(screenH-2));
        // Skip the synthetic movement generated by glfwSetCursorPos().
        glfwSetCursorPos(window,target,y);
        mx=lastX=target;
        my=y;
    }

    static bool numericChar(char c) {
        return (c>='0' && c<='9') || c=='.' || c=='-' || c=='+' || c=='e' || c=='E';
    }
    static bool parse(const std::string& s,double& out) {
        if(s.empty()) return false;
        std::istringstream stream(s);
        stream.imbue(std::locale::classic());
        stream >> std::noskipws >> out;
        return bool(stream) && stream.eof() && std::isfinite(out);
    }
    void cancelEdit() { editId.clear(); editBuffer.clear(); caret=anchor=0; keyEvents.clear(); }
    void commitEdit() {
        double d=0;
        if(!editId.empty() && parse(editBuffer,d)) { pendingId=editId; pendingValue=d; }
        cancelEdit();
    }
    size_t selectionStart() const { return std::min(caret,anchor); }
    size_t selectionEnd() const { return std::max(caret,anchor); }
    bool eraseSelection() {
        size_t l=selectionStart(),r=selectionEnd();
        if(l==r) return false;
        editBuffer.erase(l,r-l); caret=anchor=l; return true;
    }
    void insert(const std::string& s) {
        if(s.empty() || !std::all_of(s.begin(),s.end(),numericChar)) return;
        if(editBuffer.size()-(selectionEnd()-selectionStart())+s.size()>64) return;
        eraseSelection();
        editBuffer.insert(caret,s); caret+=s.size(); anchor=caret;
    }
    void processKeys() {
        // Take a copy: commit/cancel may clear the queue.
        auto events=std::move(keyEvents);
        keyEvents.clear();
        for(const auto& e:events) {
            if(editId.empty()) break;
            if(e.ch) { insert(std::string(1,e.ch)); continue; }
            bool shift=(e.mods&GLFW_MOD_SHIFT)!=0;
            bool ctrl=(e.mods&(GLFW_MOD_CONTROL|GLFW_MOD_SUPER))!=0;
            switch(e.key) {
                case GLFW_KEY_ENTER: case GLFW_KEY_KP_ENTER: commitEdit(); break;
                case GLFW_KEY_ESCAPE: cancelEdit(); break;
                case GLFW_KEY_A: if(ctrl) { anchor=0; caret=editBuffer.size(); } break;
                case GLFW_KEY_C: case GLFW_KEY_X:
                    if(ctrl && selectionStart()!=selectionEnd()) {
                        std::string s=editBuffer.substr(selectionStart(),selectionEnd()-selectionStart());
                        glfwSetClipboardString(window,s.c_str());
                        if(e.key==GLFW_KEY_X) eraseSelection();
                    }
                    break;
                case GLFW_KEY_V:
                    if(ctrl) {
                        const char* clip=glfwGetClipboardString(window);
                        if(clip) {
                            std::string s(clip);
                            size_t a=s.find_first_not_of(" \t\r\n"),b=s.find_last_not_of(" \t\r\n");
                            if(a!=std::string::npos) insert(s.substr(a,b-a+1));
                        }
                    }
                    break;
                case GLFW_KEY_BACKSPACE:
                    if(!eraseSelection() && caret>0) { editBuffer.erase(--caret,1); anchor=caret; }
                    break;
                case GLFW_KEY_DELETE:
                    if(!eraseSelection() && caret<editBuffer.size()) editBuffer.erase(caret,1);
                    break;
                case GLFW_KEY_LEFT:
                    if(!shift && caret!=anchor) caret=selectionStart();
                    else if(caret>0) --caret;
                    if(!shift) anchor=caret;
                    break;
                case GLFW_KEY_RIGHT:
                    if(!shift && caret!=anchor) caret=selectionEnd();
                    else if(caret<editBuffer.size()) ++caret;
                    if(!shift) anchor=caret;
                    break;
                case GLFW_KEY_HOME: caret=0; if(!shift) anchor=caret; break;
                case GLFW_KEY_END: caret=editBuffer.size(); if(!shift) anchor=caret; break;
                default: break;
            }
        }
    }
    template<class T>
    static std::string format(T value,int precision,bool exact=false) {
        if constexpr(std::is_integral<T>::value) { return std::to_string(value); }
        else {
            std::ostringstream s;
            s.imbue(std::locale::classic());
            if(exact) s<<std::setprecision(std::numeric_limits<T>::max_digits10)<<value;
            else {
                double mag=std::abs(double(value));
                if(mag>=1e7 || (mag>0 && mag<std::pow(10.0,-std::clamp(precision,0,9))))
                    s<<std::scientific<<std::setprecision(std::min(precision<0?0:precision,5))<<value;
                else s<<std::fixed<<std::setprecision(std::clamp(precision,0,9))<<value;
            }
            return s.str();
        }
    }
    template<class T>
    static void bounds(T lo,T hi,double& a,double& b) {
        a=std::isfinite(double(lo)) ? double(lo) : double(std::numeric_limits<T>::lowest());
        b=std::isfinite(double(hi)) ? double(hi) : double(std::numeric_limits<T>::max());
        if(a>b) std::swap(a,b);
    }
    template<class T>
    static void assign(T& value,double d,double lo,double hi) {
        if(!std::isfinite(d)) return;
        d=std::clamp(d,lo,hi);
        if constexpr(std::is_integral<T>::value) d=std::round(d);
        value=static_cast<T>(d);
    }
    void requireFrame() const {
        if(!frameOpen) throw std::logic_error("Call HudRenderer::beginFrame(window) before widgets");
    }
    template<class T>
    void applyPending(const std::string& id,T& value,double lo,double hi) {
        if(pendingId==id) { assign(value,pendingValue,lo,hi); pendingId.clear(); }
    }
    template<class T>
    void startEdit(const std::string& id,T value,Rect r,int precision) {
        editId=id; editBuffer=format(value,precision,true);
        anchor=0; caret=editBuffer.size(); editRect=r; editSeen=true;
        keyEvents.clear();
    }
    void drawField(Rect r,const std::string& value,bool editing,bool hot) {
        rect(r, hot ? style.hover : style.field);
        border(r, editing || hot ? style.accent : style.border);
        const float pad=6, advance=9*style.textScale;
        size_t cap=textCapacity(r.w-2*pad);
        if(!cap) return;
        float ty=r.y+(r.h-lineHeight())/2;
        if(!editing) {
            // Keep the entire number visible even for a narrow field.
            float scale=std::min(style.textScale,(r.w-2*pad)/std::max(9.0f,9.0f*float(value.size())));
            float tx=r.x+r.w-pad-9*scale*value.size();
            label(value,tx,r.y+(r.h-8*scale)/2,scale,scale,style.text);
            return;
        }
        size_t first=caret>cap ? caret-cap : 0;
        std::string shown=editBuffer.substr(first,cap);
        size_t l=std::max(selectionStart(),first);
        size_t rr=std::min(selectionEnd(),first+shown.size());
        if(rr>l) rect({r.x+pad+(l-first)*advance,ty-3,(rr-l)*advance,lineHeight()+6},
                      glm::vec4(style.accent.r,style.accent.g,style.accent.b,0.35f));
        text(shown,r.x+pad,ty,style.text);
        float cx=r.x+pad+(caret-first)*advance;
        rect({cx,ty-2,1.5f,lineHeight()+4},style.accent);
    }

    template<class T>
    bool sliderImpl(const std::string& name,T& value,float x,float y,float w,T min,T max,int precision) {
        requireFrame();
        const std::string id="S:"+name;
        T before=value;
        double lo,hi; bounds(min,max,lo,hi);
        assign(value,std::isfinite(double(value))?double(value):lo,lo,hi);
        w=std::max(80.0f,w);
        const float cy=y+32, left=x+8, right=x+w-8;
        Rect hit{x,y+19,w,26};
        start(id,Part::Slider,hit);
        bool a=active(id,Part::Slider), hot=over(hit);
        if(a && (down || released)) {
            double t=std::clamp((mx-left)/(right-left),0.0,1.0);
            assign(value,lo+(hi-lo)*t,lo,hi);
        }
        double t=hi==lo ? 0.0 : (double(value)-lo)/(hi-lo);
        float k=left+float(t)*(right-left);
        std::string s=format(value,precision);
        float sw=std::min(textWidth(s),w*0.5f);
        fittedText(visibleLabel(name),x,y,w-sw-8,style.text);
        float numberScale=std::min(style.textScale,sw/std::max(9.0f,9.0f*float(s.size())));
        label(s,x+w-9*numberScale*s.size(),y,numberScale,numberScale,style.muted);
        rect({left,cy-3,right-left,6},style.field);
        rect({left,cy-3,k-left,6},style.accent);
        knob(k,cy,a||hot?8.0f:7.0f,a||hot?style.accent:style.text);
        return value!=before;
    }

    template<class T>
    bool dragImpl(const std::string& name,T& value,float x,float y,float w,double speed,T min,T max,int precision) {
        requireFrame();
        std::string id="D:"+name;
        T before=value;
        double lo,hi; bounds(min,max,lo,hi);
        assign(value,std::isfinite(double(value))?double(value):lo,lo,hi);
        applyPending(id,value,lo,hi);
        w=std::max(90.0f,w);
        float fw=std::min(w,std::max(84.0f,w*0.5f));
        Rect field{x+w-fw,y+2,fw,26};
        if(start(id,Part::Drag,field)) {
            dragging=false; pressX=lastX=mx; dragAccumulator=double(value);
        }
        bool a=active(id,Part::Drag), hot=over(field);
        if(a && (down || released)) {
            if(!dragging && std::abs(mx-pressX)>=3.0) {
                if(editId==id) { commitEdit(); applyPending(id,value,lo,hi); }
                dragging=true; dragAccumulator=double(value);
                double initial=mx-pressX;
                dragAccumulator=std::clamp(dragAccumulator+initial*speed,lo,hi);
                assign(value,dragAccumulator,lo,hi);
                lastX=mx;
                if(down) { startInfiniteDrag(); wrapCursor(); }
            } else if(dragging) {
                double delta=mx-lastX;
                dragAccumulator=std::clamp(dragAccumulator+delta*speed,lo,hi);
                assign(value,dragAccumulator,lo,hi);
                lastX=mx;
                wrapCursor();
            }
        }
        if(a && released) {
            if(!dragging && field.contains(mx,my)) {
                if(editId!=id) startEdit(id,value,field,precision);
                else {
                    // A repeated click places the caret in the visible text.
                    size_t cap=textCapacity(field.w-12);
                    size_t first=caret>cap ? caret-cap : 0;
                    double index=std::max(0.0,std::round((mx-field.x-6)/std::max(1.0f,9*style.textScale)));
                    caret=anchor=std::min(editBuffer.size(),first+static_cast<size_t>(index));
                }
            }
        }
        bool e=editId==id;
        if(e) { editRect=field; editSeen=true; }
        fittedText(visibleLabel(name),x,y+(dragHeight-lineHeight())/2,field.x-x-8,style.text);
        drawField(field,format(value,precision),e,a||hot);
        return value!=before;
    }

public:
    void init() {
        if(initialized) return;
        const char* vs=R"GLSL(#version 330 core
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUV;
layout(location=2) in vec4 aColor;
layout(location=3) in float aMode;
uniform mat4 uProj;
out vec2 vUV;
out vec4 vColor;
flat out float vMode;
void main(){
    gl_Position=uProj*vec4(aPos,0.0,1.0);
    vUV=aUV; vColor=aColor; vMode=aMode;
})GLSL";
        const char* fs=R"GLSL(#version 330 core
in vec2 vUV;
in vec4 vColor;
flat in float vMode;
uniform sampler2D uFont;
out vec4 fragColor;
void main(){
    if(vMode>0.5){
        float a=texture(uFont,vUV).r;
        if(a<0.5) discard;
        fragColor=vec4(vColor.rgb,vColor.a*a);
    } else fragColor=vColor;
})GLSL";
        GLuint v=compile(GL_VERTEX_SHADER,vs), f=0;
        try { f=compile(GL_FRAGMENT_SHADER,fs); }
        catch(...) { glDeleteShader(v); throw; }
        shaderProgram=glCreateProgram();
        glAttachShader(shaderProgram,v); glAttachShader(shaderProgram,f);
        glLinkProgram(shaderProgram);
        glDeleteShader(v); glDeleteShader(f);
        GLint ok=0;
        glGetProgramiv(shaderProgram,GL_LINK_STATUS,&ok);
        if(!ok) {
            GLint n=0;
            glGetProgramiv(shaderProgram,GL_INFO_LOG_LENGTH,&n);
            std::vector<char> log(static_cast<size_t>(std::max(1,n)),0);
            glGetProgramInfoLog(shaderProgram,n,nullptr,log.data());
            glDeleteProgram(shaderProgram); shaderProgram=0;
            throw std::runtime_error(std::string("HUD program: ")+log.data());
        }
        GLint oldProgram,oldVao,oldBuffer,oldActive,oldTex,oldUnpack,oldPbo,oldRow,oldSkipRows,oldSkipPixels;
        glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&oldVao);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&oldBuffer);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
        glGetIntegerv(GL_UNPACK_ALIGNMENT,&oldUnpack);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&oldPbo);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH,&oldRow);
        glGetIntegerv(GL_UNPACK_SKIP_ROWS,&oldSkipRows);
        glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&oldSkipPixels);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTex);

        std::vector<uint8_t> atlas(96*8*8,0);
        for(int ch=32;ch<128;++ch) {
            const uint8_t* g=getGlyph(static_cast<char>(ch));
            for(int row=0;row<8;++row) for(int bit=0;bit<8;++bit)
                if(g[row]&(1<<(7-bit))) atlas[row*768+(ch-32)*8+bit]=255;
        }
        glGenTextures(1,&fontTex);
        glBindTexture(GL_TEXTURE_2D,fontTex);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
        glTexImage2D(GL_TEXTURE_2D,0,GL_R8,768,8,0,GL_RED,GL_UNSIGNED_BYTE,atlas.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);

        glGenVertexArrays(1,&vao); glGenBuffers(1,&vbo);
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,x)));
        glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,u)));
        glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,r)));
        glVertexAttribPointer(3,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,mode)));
        for(GLuint i=0;i<4;++i) glEnableVertexAttribArray(i);
        glUseProgram(shaderProgram);
        projLoc=glGetUniformLocation(shaderProgram,"uProj");
        glUniform1i(glGetUniformLocation(shaderProgram,"uFont"),0);

        glUseProgram(oldProgram);
        glBindVertexArray(oldVao); glBindBuffer(GL_ARRAY_BUFFER,oldBuffer);
        glBindTexture(GL_TEXTURE_2D,oldTex); glActiveTexture(oldActive);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,oldPbo);
        glPixelStorei(GL_UNPACK_ALIGNMENT,oldUnpack);
        glPixelStorei(GL_UNPACK_ROW_LENGTH,oldRow);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,oldSkipRows);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,oldSkipPixels);
        initialized=true;
    }

    // Use Auto (default) for cursor wrapping on Windows/X11 and infinite
    // relative movement on Wayland. Disabled hides the cursor only while dragging.
    void setDragCursorMode(DragCursorMode mode) { dragCursorMode=mode; }

    // Call after glfwPollEvents(), once per frame. All widget coordinates are
    // logical window pixels from the top-left, including on HiDPI displays.
    void beginFrame(GLFWwindow* w) {
        if(!initialized || !w) throw std::logic_error("HUD init/window required");
        if(frameOpen) throw std::logic_error("HUD frame is already open");
        if(window && window!=w) { clearActive(); cancelEdit(); wasDown=false; }
        window=w; frameOpen=true;
        vertices.clear();
        glfwGetWindowSize(w,&screenW,&screenH);
        glfwGetFramebufferSize(w,&fbW,&fbH);
        glfwGetCursorPos(w,&mx,&my);
        down=glfwGetMouseButton(w,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS;
        pressed=down && !wasDown; released=!down && wasDown; wasDown=down;
        bool focused=glfwGetWindowAttrib(w,GLFW_FOCUSED)==GLFW_TRUE;
        pointerAvailable=focused && (cursorCaptured || glfwGetInputMode(w,GLFW_CURSOR)==GLFW_CURSOR_NORMAL);
        hovered=false; pressConsumed=false; activeSeen=false; editSeen=false;
        if(!focused || !pointerAvailable) { clearActive(); cancelEdit(); pendingId.clear(); pressed=released=false; }
        else {
            processKeys();
            if(pressed && !editId.empty() && !editRect.contains(mx,my)) commitEdit();
        }
    }
    // Call after the scene is rendered (with its destination FBO bound).
    // Uses a single batched draw for the entire HUD, then restores GL state.
    void endFrame() {
        requireFrame();
        if(!activeSeen || !down) clearActive();
        if(!editSeen && !editId.empty()) cancelEdit();
        pendingId.clear();
        hoverLast=hovered;
        flush(screenW,screenH,true);
        frameOpen=false;
    }

    // Forward existing GLFW callbacks to these methods, rather than replacing
    // them. Returns true when a focused numeric input consumes the event.
    bool onChar(unsigned int codepoint) {
        if(editId.empty()) return false;
        if(codepoint<128 && numericChar(static_cast<char>(codepoint)))
            keyEvents.push_back({0,0,static_cast<char>(codepoint)});
        return true;
    }
    bool onKey(int key,int action,int mods) {
        if(editId.empty()) return false;
        if(action==GLFW_PRESS || action==GLFW_REPEAT) keyEvents.push_back({key,mods,0});
        return true;
    }

    // Query after submitting widgets. Suppress camera mouse/keyboard handling
    // while the corresponding HUD interaction is active.
    bool wantsMouse() const { return !activeId.empty() || (frameOpen?hovered:hoverLast); }
    bool wantsKeyboard() const { return !editId.empty(); }

    // Original API: coordinates are in the supplied screen dimensions.
    // During a frame, these are scaled to the logical window size; otherwise
    // each call draws immediately into the current viewport.
    void drawRect(float x,float y,float w,float h,glm::vec4 color,int sw,int sh) {
        if(!initialized || sw<=0 || sh<=0) return;
        if(frameOpen) {
            float sx=float(screenW)/sw,sy=float(screenH)/sh;
            rect({x*sx,y*sy,w*sx,h*sy},color);
        } else { rect({x,y,w,h},color); flush(sw,sh,false); }
    }
    void drawText(const std::string& s,float x,float y,float scale,glm::vec4 color,int sw,int sh) {
        if(!initialized || sw<=0 || sh<=0 || scale<=0) return;
        if(frameOpen) {
            float sx=float(screenW)/sw,sy=float(screenH)/sh;
            label(s,x*sx,y*sy,scale*sx,scale*sy,color);
        } else { label(s,x,y,scale,scale,color); flush(sw,sh,false); }
    }
    // Convenient logical-window overloads inside beginFrame()/endFrame().
    void drawRect(float x,float y,float w,float h,glm::vec4 color) {
        requireFrame(); rect({x,y,w,h},color);
    }
    void drawText(const std::string& s,float x,float y,float scale,glm::vec4 color) {
        requireFrame(); label(s,x,y,scale,scale,color);
    }

    void drawProgressBar(const std::string& name, float value, float maxValue, float x, float y, float width, glm::vec4 color, float threshold = -1.0f){
        requireFrame();

        //Calculate the filled fraction
        float fraction = maxValue>0.0f?std::clamp(value/maxValue,0.0f,1.0f):0.0f;

        //Display the label and current value
        std::string valueText = format(value,2)+" / "+format(maxValue,2);
        float valueWidth = textWidth(valueText);

        fittedText(name,x,y,width-valueWidth-8.0f,style.text);
        text(valueText,x+width-valueWidth,y,style.muted);

        //Draw the background and filled portion
        rect({x,y+18.0f,width,9.0f},style.field);
        rect({x,y+18.0f,width*fraction,9.0f},color);

        //Draw the threshold marker
        if(threshold>=0.0f && maxValue>0.0f){
            float thresholdFraction = std::clamp(threshold/maxValue,0.0f,1.0f);
            float markerX = x+width*thresholdFraction;

            rect({markerX-1.0f,y+15.0f,2.0f,15.0f},style.text);
        }
    }

    // Stable, unique IDs required. "Mass##particle" displays only "Mass".
    // Each widget returns true when it changes the referenced value.
    bool sliderFloat(const std::string& name,float& value,float x,float y,float width,float min,float max,int precision=2) {
        return sliderImpl(name,value,x,y,width,min,max,precision);
    }
    bool sliderInt(const std::string& name,int& value,float x,float y,float width,int min,int max) {
        return sliderImpl(name,value,x,y,width,min,max,0);
    }
    // Single click/release: select all and type; Enter or click outside commits,
    // Escape cancels. Hold and drag horizontally: change by speed units per pixel.
    // Default bounds allow essentially unlimited dragging (up to the type limit).
    bool dragFloat(const std::string& name,float& value,float x,float y,float width=240,float speed=0.01f,
                   float min=std::numeric_limits<float>::lowest(),float max=std::numeric_limits<float>::max(),int precision=3) {
        return dragImpl(name,value,x,y,width,std::isfinite(speed)?std::abs(double(speed)):0.0,min,max,precision);
    }
    bool dragInt(const std::string& name,int& value,float x,float y,float width=240,float speed=1.0f,
                 int min=std::numeric_limits<int>::lowest(),int max=std::numeric_limits<int>::max()) {
        return dragImpl(name,value,x,y,width,std::isfinite(speed)?std::abs(double(speed)):0.0,min,max,0);
    }

    // HSV editor with main hue bar, saturation/value plane, alpha gradient,
    // checkerboard-backed preview and 8-bit RGB + normalized alpha readout.
    // The live glm::vec4 is always in [0,1] and is ready to use as a uniform.
    bool colorPicker(const std::string& name,glm::vec4& rgba,float x,float y,float width=280) {
        requireFrame();
        std::string id="C:"+name;
        glm::vec4 before=rgba;
        rgba={saturate(rgba.r),saturate(rgba.g),saturate(rgba.b),saturate(rgba.a)};
        width=std::max(width,190.0f);
        float h=svHeight(width), pad=10;
        Rect outer{x,y,width,colorPickerHeight(width)};
        Rect sv{x+pad,y+30,width-2*pad-28,h};
        Rect hue{sv.x+sv.w+8,sv.y,20,h};
        Rect alpha{x+pad,sv.y+h+29,width-2*pad,16};
        Rect preview{x+pad,alpha.y+alpha.h+9,width-2*pad,27};

        auto& mem=colors[id];
        glm::vec3 rgb(rgba);
        glm::vec3 hsv=rgbToHsv(rgb,mem.h,mem.s);
        // Preserve an explicitly chosen hue when saturation/value is zero,
        // including exact red at the bottom end of the hue strip (H = 1).
        if(mem.initialized && rgb==mem.last) { hsv.x=mem.h; hsv.y=mem.s; }
        bool changedHSV=false;
        start(id,Part::SV,sv);
        start(id,Part::Hue,hue);
        start(id,Part::Alpha,alpha);
        if(active(id,Part::SV) && (down || released)) {
            hsv.y=saturate(float((mx-sv.x)/sv.w));
            hsv.z=1-saturate(float((my-sv.y)/sv.h));
            changedHSV=true;
        }
        if(active(id,Part::Hue) && (down || released)) {
            hsv.x=saturate(float((my-hue.y)/hue.h));
            changedHSV=true;
        }
        if(active(id,Part::Alpha) && (down || released))
            rgba.a=saturate(float((mx-alpha.x)/alpha.w));
        if(changedHSV) {
            rgb=hsvToRgb(hsv.x,hsv.y,hsv.z);
            rgba.r=rgb.r; rgba.g=rgb.g; rgba.b=rgb.b;
        }
        mem={hsv.x,hsv.y,glm::vec3(rgba),true};
        over(outer);
        rect(outer,style.panel); border(outer,style.border);
        fittedText(visibleLabel(name),x+pad,y+10,width-2*pad,style.text);

        // S-V gradient: horizontal white -> hue, then black overlay whose
        // alpha grows vertically. Gives V*((1-S)*white + S*hue).
        glm::vec4 pure(hsvToRgb(hsv.x,1,1),1), white(1);
        gradient(sv,white,pure,pure,white);
        gradient(sv,glm::vec4(0,0,0,0),glm::vec4(0,0,0,0),glm::vec4(0,0,0,1),glm::vec4(0,0,0,1));
        border(sv,style.border);
        for(int i=0;i<6;++i) {
            Rect stripe{hue.x,hue.y+hue.h*i/6,hue.w,hue.h/6};
            glm::vec4 top(hsvToRgb(i/6.0f,1,1),1),bottom(hsvToRgb((i+1)/6.0f,1,1),1);
            gradient(stripe,top,top,bottom,bottom);
        }
        border(hue,style.border);
        float cx=sv.x+hsv.y*sv.w,cy=sv.y+(1-hsv.z)*sv.h;
        circle(cx,cy,7,glm::vec4(0,0,0,1));
        circle(cx,cy,5.5f,glm::vec4(1));
        circle(cx,cy,3.5f,glm::vec4(glm::vec3(rgba),1));
        float hy=hue.y+hsv.x*hue.h;
        border({hue.x-2,hy-3,hue.w+4,6},glm::vec4(0,0,0,1),2);
        border({hue.x-1,hy-2,hue.w+2,4},glm::vec4(1),1);
        text("ALPHA",alpha.x,alpha.y-16,style.muted);
        std::string as=format(rgba.a,2);
        text(as,alpha.x+alpha.w-textWidth(as),alpha.y-16,style.text);
        checker(alpha);
        glm::vec4 transparent(glm::vec3(rgba),0),opaque(glm::vec3(rgba),1);
        gradient(alpha,transparent,opaque,opaque,transparent);
        border(alpha,style.border);
        float ax=alpha.x+rgba.a*alpha.w;
        knob(ax,alpha.y+alpha.h/2,6,style.text);
        checker(preview); rect(preview,rgba); border(preview,style.border);
        auto byte=[](float v){ return std::to_string(int(std::lround(v*255))); };
        std::string rgbText="RGB "+byte(rgba.r)+", "+byte(rgba.g)+", "+byte(rgba.b);
        fittedText(rgbText,preview.x,preview.y+preview.h+7,preview.w,style.text);
        return rgba!=before;
    }

    void cleanup() {
        clearActive(); cancelEdit(); pendingId.clear(); colors.clear();
        vertices.clear(); window=nullptr; frameOpen=false; wasDown=false; hoverLast=false;
        if(!initialized) return;
        glDeleteVertexArrays(1,&vao); glDeleteBuffers(1,&vbo);
        glDeleteTextures(1,&fontTex); glDeleteProgram(shaderProgram);
        vao=vbo=fontTex=shaderProgram=0; projLoc=-1; initialized=false;
    }
};

#endif // HUD_H
