// OpenGL ES 2 functions, loaded at runtime through SDL so the same code runs on Android and on
// desktop Mesa (tests under Xvfb).
#pragma once
#include <SDL.h>
#include <SDL_opengles2.h>

namespace mg {

#define MG_GL_FUNCS(X) \
    X(void, glActiveTexture, GLenum) \
    X(void, glAttachShader, GLuint, GLuint) \
    X(void, glBindAttribLocation, GLuint, GLuint, const GLchar*) \
    X(void, glBindBuffer, GLenum, GLuint) \
    X(void, glBindFramebuffer, GLenum, GLuint) \
    X(void, glBindTexture, GLenum, GLuint) \
    X(void, glBlendFunc, GLenum, GLenum) \
    X(void, glBlendFuncSeparate, GLenum, GLenum, GLenum, GLenum) \
    X(void, glBufferData, GLenum, GLsizeiptr, const void*, GLenum) \
    X(GLenum, glCheckFramebufferStatus, GLenum) \
    X(void, glClear, GLbitfield) \
    X(void, glClearColor, GLfloat, GLfloat, GLfloat, GLfloat) \
    X(void, glCompileShader, GLuint) \
    X(GLuint, glCreateProgram, void) \
    X(GLuint, glCreateShader, GLenum) \
    X(void, glDeleteFramebuffers, GLsizei, const GLuint*) \
    X(void, glDeleteProgram, GLuint) \
    X(void, glDeleteShader, GLuint) \
    X(void, glDeleteTextures, GLsizei, const GLuint*) \
    X(void, glDisable, GLenum) \
    X(void, glDrawArrays, GLenum, GLint, GLsizei) \
    X(void, glEnable, GLenum) \
    X(void, glEnableVertexAttribArray, GLuint) \
    X(void, glFramebufferTexture2D, GLenum, GLenum, GLenum, GLuint, GLint) \
    X(void, glGenBuffers, GLsizei, GLuint*) \
    X(void, glGenFramebuffers, GLsizei, GLuint*) \
    X(void, glGenTextures, GLsizei, GLuint*) \
    X(GLenum, glGetError, void) \
    X(void, glGetIntegerv, GLenum, GLint*) \
    X(void, glGetProgramInfoLog, GLuint, GLsizei, GLsizei*, GLchar*) \
    X(void, glGetProgramiv, GLuint, GLenum, GLint*) \
    X(void, glGetShaderInfoLog, GLuint, GLsizei, GLsizei*, GLchar*) \
    X(void, glGetShaderiv, GLuint, GLenum, GLint*) \
    X(GLint, glGetUniformLocation, GLuint, const GLchar*) \
    X(void, glLinkProgram, GLuint) \
    X(void, glPixelStorei, GLenum, GLint) \
    X(void, glReadPixels, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*) \
    X(void, glScissor, GLint, GLint, GLsizei, GLsizei) \
    X(void, glShaderSource, GLuint, GLsizei, const GLchar* const*, const GLint*) \
    X(void, glTexImage2D, GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) \
    X(void, glTexParameteri, GLenum, GLenum, GLint) \
    X(void, glUniform1f, GLint, GLfloat) \
    X(void, glUniform1i, GLint, GLint) \
    X(void, glUniform2f, GLint, GLfloat, GLfloat) \
    X(void, glUniform3f, GLint, GLfloat, GLfloat, GLfloat) \
    X(void, glUniform4f, GLint, GLfloat, GLfloat, GLfloat, GLfloat) \
    X(void, glUniformMatrix4fv, GLint, GLsizei, GLboolean, const GLfloat*) \
    X(void, glUseProgram, GLuint) \
    X(void, glVertexAttribPointer, GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) \
    X(void, glViewport, GLint, GLint, GLsizei, GLsizei)

struct GL {
#define MG_GL_DECL(ret, name, ...) ret (*name)(__VA_ARGS__) = nullptr;
    MG_GL_FUNCS(MG_GL_DECL)
#undef MG_GL_DECL
    // Loads every function; returns the name of the first missing one, or nullptr.
    const char* load() {
#define MG_GL_LOAD(ret, name, ...) \
    name = reinterpret_cast<ret (*)(__VA_ARGS__)>(SDL_GL_GetProcAddress(#name)); \
    if (!name) return #name;
        MG_GL_FUNCS(MG_GL_LOAD)
#undef MG_GL_LOAD
        return nullptr;
    }
};

} // namespace mg
