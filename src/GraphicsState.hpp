#pragma once

#include "pixie/render/gl/GlVertexArray.hpp"

#include <array>

namespace titan {

// Puts back what the engine had set, after a drawing of our own.
class RestoreGraphics {
public:
    RestoreGraphics() {
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw_);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_);
        glGetIntegerv(GL_VIEWPORT, viewport_.data());
        glGetIntegerv(GL_CURRENT_PROGRAM, &program_);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vertexArray_);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture_);
        glGetIntegerv(GL_DEPTH_FUNC, &depthFunc_);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite_);
        glGetFloatv(GL_COLOR_CLEAR_VALUE, clear_.data());
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture_);
        glGetIntegerv(GL_SAMPLER_BINDING, &sampler_);
    }

    ~RestoreGraphics() {
        RestoreFramebuffer();
        glUseProgram(program_);
        glBindVertexArray(vertexArray_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture_);
        glBindSampler(0, sampler_);
        glActiveTexture(activeTexture_);
        glDepthFunc(depthFunc_);
        glDepthMask(depthWrite_);
        glClearColor(clear_[0], clear_[1], clear_[2], clear_[3]);
        Set(GL_DEPTH_TEST, depth_);
        Set(GL_BLEND, blend_);
        Set(GL_CULL_FACE, cull_);
        Set(GL_SCISSOR_TEST, scissor_);
    }

    void RestoreFramebuffer() const {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, draw_);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, read_);
        glViewport(viewport_[0], viewport_[1], viewport_[2], viewport_[3]);
    }

private:
    static void Set(GLenum flag, bool enabled) { enabled ? glEnable(flag) : glDisable(flag); }

    const bool depth_ = glIsEnabled(GL_DEPTH_TEST);
    const bool blend_ = glIsEnabled(GL_BLEND);
    const bool cull_ = glIsEnabled(GL_CULL_FACE);
    const bool scissor_ = glIsEnabled(GL_SCISSOR_TEST);
    GLint draw_{}, read_{}, program_{}, vertexArray_{}, activeTexture_{}, texture_{}, sampler_{}, depthFunc_{};
    GLboolean depthWrite_{};
    std::array<GLint, 4> viewport_{};
    std::array<GLfloat, 4> clear_{};
};

} // namespace titan
