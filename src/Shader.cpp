#include "Shader.h"

#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>

namespace {
// Compiles one stage; returns 0 and fills *error on failure.
GLuint compileStage(GLenum type, const char* src, std::string* error) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        if (error)
            *error = log;
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
} // namespace

Shader::~Shader() {
    if (m_program)
        glDeleteProgram(m_program);
}

bool Shader::build(const char* vertexSrc, const char* fragmentSrc,
                   std::string* error) {
    const GLuint vs = compileStage(GL_VERTEX_SHADER, vertexSrc, error);
    if (!vs)
        return false;
    const GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragmentSrc, error);
    if (!fs) {
        glDeleteShader(vs);
        return false;
    }

    const GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = GL_FALSE;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
        if (error)
            *error = log;
        glDeleteProgram(prog);
        return false;
    }

    if (m_program)
        glDeleteProgram(m_program);
    m_program = prog;
    return true;
}

void Shader::use() const {
    glUseProgram(m_program);
}

void Shader::setMat4(const char* name, const glm::mat4& m) const {
    glUniformMatrix4fv(glGetUniformLocation(m_program, name), 1, GL_FALSE,
                       glm::value_ptr(m));
}

void Shader::setVec3(const char* name, const glm::vec3& v) const {
    glUniform3fv(glGetUniformLocation(m_program, name), 1, glm::value_ptr(v));
}

void Shader::setFloat(const char* name, float value) const {
    glUniform1f(glGetUniformLocation(m_program, name), value);
}
