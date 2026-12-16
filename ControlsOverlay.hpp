#ifndef ControlsOverlay_hpp
#define ControlsOverlay_hpp

#if defined (__APPLE__)
    #define GL_SILENCE_DEPRECATION
    #include <OpenGL/gl3.h>
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include <cstdint>
#include <string>
#include <vector>

namespace gps {

    // Self-contained, zero-dependency 2D HUD overlay for controls (toggle with H)
    class ControlsOverlay {
    public:
        void init() {
            const char* vsSrc = R"(#version 410 core
                layout(location = 0) in vec2 aPos;
                layout(location = 1) in vec4 aCol;
                out vec4 vCol;
                uniform vec2 uScreen;
                void main() {
                    vec2 ndc = vec2((aPos.x / uScreen.x) * 2.0 - 1.0,
                                    1.0 - (aPos.y / uScreen.y) * 2.0);
                    gl_Position = vec4(ndc, 0.0, 1.0);
                    vCol = aCol;
                })";
            const char* fsSrc = R"(#version 410 core
                in vec4 vCol;
                out vec4 fColor;
                void main() { fColor = vCol; })";

            GLuint vs = glCreateShader(GL_VERTEX_SHADER);
            glShaderSource(vs, 1, &vsSrc, nullptr);
            glCompileShader(vs);
            GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
            glShaderSource(fs, 1, &fsSrc, nullptr);
            glCompileShader(fs);

            program = glCreateProgram();
            glAttachShader(program, vs);
            glAttachShader(program, fs);
            glLinkProgram(program);
            glDeleteShader(vs);
            glDeleteShader(fs);

            locScreen = glGetUniformLocation(program, "uScreen");

            glGenVertexArrays(1, &VAO);
            glGenBuffers(1, &VBO);
            glBindVertexArray(VAO);
            glBindBuffer(GL_ARRAY_BUFFER, VBO);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(2 * sizeof(float)));
            glBindVertexArray(0);
        }

        void draw(int screenW, int screenH, const std::vector<std::string>& lines) {
            if (program == 0 || lines.empty()) return;

            verts.clear();
            const float scale = 2.0f;
            const float charW = 6.0f * scale;
            const float lineH = 9.0f * scale;
            const float pad = 10.0f;
            const float x0 = 14.0f;
            const float y0 = 14.0f;

            size_t maxCols = 0;
            for (const auto& s : lines) maxCols = std::max(maxCols, s.size());
            float boxW = maxCols * charW + pad * 2.0f;
            float boxH = lines.size() * lineH + pad * 2.0f;

            // Semi-transparent dark background panel
            pushRect(x0, y0, boxW, boxH, 0.04f, 0.05f, 0.08f, 0.68f);

            // Draw each line of text
            for (size_t i = 0; i < lines.size(); ++i) {
                float r = (i == 0) ? 1.0f : 0.92f;
                float g = (i == 0) ? 0.84f : 0.94f;
                float b = (i == 0) ? 0.30f : 0.96f;
                drawText(x0 + pad, y0 + pad + i * lineH, scale, lines[i], r, g, b, 1.0f);
            }

            GLboolean depthWas = glIsEnabled(GL_DEPTH_TEST);
            GLboolean cullWas = glIsEnabled(GL_CULL_FACE);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_CULL_FACE);
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

            glUseProgram(program);
            glUniform2f(locScreen, static_cast<float>(screenW), static_cast<float>(screenH));

            glBindVertexArray(VAO);
            glBindBuffer(GL_ARRAY_BUFFER, VBO);
            glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_DYNAMIC_DRAW);
            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size() / 6));
            glBindVertexArray(0);

            if (depthWas) glEnable(GL_DEPTH_TEST);
            if (cullWas) glEnable(GL_CULL_FACE);
        }

        void cleanup() {
            if (VBO) { glDeleteBuffers(1, &VBO); VBO = 0; }
            if (VAO) { glDeleteVertexArrays(1, &VAO); VAO = 0; }
            if (program) { glDeleteProgram(program); program = 0; }
        }

    private:
        GLuint program = 0, VAO = 0, VBO = 0;
        GLint locScreen = -1;
        std::vector<float> verts;

        void pushRect(float x, float y, float w, float h, float r, float g, float b, float a) {
            float v[36] = {
                x,     y,     r, g, b, a,
                x + w, y,     r, g, b, a,
                x + w, y + h, r, g, b, a,
                x,     y,     r, g, b, a,
                x + w, y + h, r, g, b, a,
                x,     y + h, r, g, b, a
            };
            verts.insert(verts.end(), v, v + 36);
        }

        static const uint8_t* glyph5x7(char c) {
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            static const uint8_t SPACE[7] = {0,0,0,0,0,0,0};
            static const uint8_t A[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
            static const uint8_t B[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E};
            static const uint8_t C[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
            static const uint8_t D[7]={0x1C,0x12,0x11,0x11,0x11,0x12,0x1C};
            static const uint8_t E[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
            static const uint8_t F[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10};
            static const uint8_t G[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F};
            static const uint8_t H[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
            static const uint8_t I[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E};
            static const uint8_t J[7]={0x07,0x02,0x02,0x02,0x12,0x12,0x0C};
            static const uint8_t K[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11};
            static const uint8_t L[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
            static const uint8_t M[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11};
            static const uint8_t N[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11};
            static const uint8_t O[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
            static const uint8_t P[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
            static const uint8_t Q[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D};
            static const uint8_t R[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
            static const uint8_t S[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
            static const uint8_t T[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
            static const uint8_t U[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E};
            static const uint8_t V[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
            static const uint8_t W[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11};
            static const uint8_t X[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11};
            static const uint8_t Y[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04};
            static const uint8_t Z[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F};
            static const uint8_t D0[7]={0x0E,0x11,0x13,0x15,0x19,0x11,0x0E};
            static const uint8_t D1[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E};
            static const uint8_t D2[7]={0x0E,0x11,0x01,0x02,0x04,0x08,0x1F};
            static const uint8_t D3[7]={0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E};
            static const uint8_t D4[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02};
            static const uint8_t D5[7]={0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E};
            static const uint8_t D6[7]={0x0E,0x10,0x10,0x1E,0x11,0x11,0x0E};
            static const uint8_t D7[7]={0x1F,0x01,0x02,0x04,0x08,0x08,0x08};
            static const uint8_t D8[7]={0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E};
            static const uint8_t D9[7]={0x0E,0x11,0x11,0x0F,0x01,0x01,0x0E};
            static const uint8_t COLON[7]={0x00,0x04,0x04,0x00,0x04,0x04,0x00};
            static const uint8_t SLASH[7]={0x01,0x02,0x02,0x04,0x08,0x08,0x10};
            static const uint8_t DASH[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00};
            static const uint8_t LBR[7]={0x0E,0x08,0x08,0x08,0x08,0x08,0x0E};
            static const uint8_t RBR[7]={0x0E,0x02,0x02,0x02,0x02,0x02,0x0E};
            static const uint8_t LPAR[7]={0x02,0x04,0x08,0x08,0x08,0x04,0x02};
            static const uint8_t RPAR[7]={0x08,0x04,0x02,0x02,0x02,0x04,0x08};
            static const uint8_t COMMA[7]={0x00,0x00,0x00,0x00,0x04,0x04,0x08};

            switch (c) {
                case 'A': return A; case 'B': return B; case 'C': return C; case 'D': return D;
                case 'E': return E; case 'F': return F; case 'G': return G; case 'H': return H;
                case 'I': return I; case 'J': return J; case 'K': return K; case 'L': return L;
                case 'M': return M; case 'N': return N; case 'O': return O; case 'P': return P;
                case 'Q': return Q; case 'R': return R; case 'S': return S; case 'T': return T;
                case 'U': return U; case 'V': return V; case 'W': return W; case 'X': return X;
                case 'Y': return Y; case 'Z': return Z;
                case '0': return D0; case '1': return D1; case '2': return D2; case '3': return D3;
                case '4': return D4; case '5': return D5; case '6': return D6; case '7': return D7;
                case '8': return D8; case '9': return D9;
                case ':': return COLON; case '/': return SLASH; case '-': return DASH;
                case '[': return LBR; case ']': return RBR; case '(': return LPAR; case ')': return RPAR;
                case ',': return COMMA;
                default: return SPACE;
            }
        }

        void drawText(float x, float y, float scale, const std::string& text,
                      float r, float g, float b, float a) {
            float cursorX = x;
            for (char c : text) {
                const uint8_t* gBits = glyph5x7(c);
                for (int row = 0; row < 7; ++row) {
                    for (int col = 0; col < 5; ++col) {
                        if (gBits[row] & (1 << (4 - col))) {
                            pushRect(cursorX + col * scale, y + row * scale, scale, scale, r, g, b, a);
                        }
                    }
                }
                cursorX += 6.0f * scale;
            }
        }
    };
}

#endif /* ControlsOverlay_hpp */
