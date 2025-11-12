#pragma once
#include <glad/glad.h>

// Unit cube for skybox and IBL capture (position-only, 36 vertices)
class UnitCube {
public:
    UnitCube();
    ~UnitCube();

    void Draw() const;

private:
    GLuint vao;
    GLuint vbo;
};
