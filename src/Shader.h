#pragma once

#include <string>

#include <glm/glm.hpp>

// A compiled+linked GLSL program with a few typed uniform setters.
class Shader {
public:
    Shader() = default;
    ~Shader();
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    bool build(const char* vertexSrc, const char* fragmentSrc,
               std::string* error);
    void use() const;

    void setMat4(const char* name, const glm::mat4& m) const;
    void setVec3(const char* name, const glm::vec3& v) const;
    void setFloat(const char* name, float value) const;

private:
    unsigned int m_program = 0;
};
