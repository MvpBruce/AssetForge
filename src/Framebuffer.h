#pragma once

// An offscreen render target (color texture + depth) that the viewport panel
// displays via ImGui::Image. Recreated automatically when the panel resizes.
class Framebuffer {
public:
    Framebuffer() = default;
    ~Framebuffer();
    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;

    // Ensures the target matches (w, h), recreating attachments if needed.
    void resize(int width, int height);
    void bind() const;   // sets viewport and binds the FBO
    void unbind() const; // restores the default framebuffer

    unsigned int colorTexture() const { return m_color; }
    int width() const { return m_width; }
    int height() const { return m_height; }
    bool valid() const { return m_fbo != 0; }

private:
    void destroy();

    unsigned int m_fbo = 0;
    unsigned int m_color = 0;
    unsigned int m_depth = 0;
    int m_width = 0;
    int m_height = 0;
};
