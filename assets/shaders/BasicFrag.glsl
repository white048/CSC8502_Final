#version 330 core
in vec4 vertColor;
out vec4 fragColor;

void main(){
    fragColor = vertColor;  // Use vertex color (blue from cube vertices)
}
