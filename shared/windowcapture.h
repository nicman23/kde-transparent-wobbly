/*
    A window drawn into a texture of its own, again whenever it changes.

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "core/colorspace.h"
#include "core/rendertarget.h"
#include "core/renderviewport.h"
#include "effect/effecthandler.h"
#include "effect/effectwindow.h"
#include "opengl/glframebuffer.h"
#include "opengl/gltexture.h"

#include <QObject>

#include <memory>

namespace KWin
{

class WindowCapture
{
public:
    explicit WindowCapture(EffectWindow *window)
        : m_window(window)
    {
        m_damaged = QObject::connect(window, &EffectWindow::windowDamaged, [this]() {
            m_dirty = true;
        });
    }

    ~WindowCapture()
    {
        QObject::disconnect(m_damaged);
    }

    // True while the window is drawn for the capture: an effect's drawWindow() is called for it
    // then, and must draw it plainly.
    bool capturing() const
    {
        return m_capturing;
    }

    // The window, over its expanded geometry, rows bottom up; null when it has no size.
    GLTexture *texture() const
    {
        return m_texture.get();
    }

    // Draws the window into the texture if it changed since. In the encoding of the render
    // target, so that it blends with what is there without conversions. False on failure.
    bool update(const RenderTarget &renderTarget, const RenderViewport &viewport)
    {
        const qreal scale = viewport.scale();
        const RectF geometry = m_window->expandedGeometry();
        const QSize size = (geometry.size() * scale).toSize();
        if (size.isEmpty()) {
            m_framebuffer.reset();
            m_texture.reset();
            return true;
        }
        if (!m_texture || m_texture->size() != size) {
            m_framebuffer.reset();
            m_texture = GLTexture::allocate(GL_RGBA8, size);
            if (!m_texture) {
                return false;
            }
            m_texture->setFilter(GL_LINEAR);
            m_texture->setWrapMode(GL_CLAMP_TO_EDGE);
            m_framebuffer = std::make_unique<GLFramebuffer>(m_texture.get());
            if (!m_framebuffer->valid()) {
                m_framebuffer.reset();
                m_texture.reset();
                return false;
            }
            m_dirty = true;
        }
        if (m_color != renderTarget.colorDescription()) {
            m_color = renderTarget.colorDescription();
            m_dirty = true;
        }
        if (!m_dirty) {
            return true;
        }

        RenderTarget target(m_framebuffer.get(), m_color);
        RenderViewport targetViewport(geometry, scale, target, QPoint());
        GLFramebuffer::pushFramebuffer(m_framebuffer.get());
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);

        WindowPaintData data;
        data.setOpacity(1.0);
        m_capturing = true;
        const bool ok = effects->drawWindow(target, targetViewport, m_window, Effect::PAINT_WINDOW_TRANSFORMED | Effect::PAINT_WINDOW_TRANSLUCENT,
                                            Region::infinite(), data);
        m_capturing = false;
        GLFramebuffer::popFramebuffer();

        m_dirty = !ok;
        return ok;
    }

private:
    EffectWindow *m_window;
    std::unique_ptr<GLTexture> m_texture;
    std::unique_ptr<GLFramebuffer> m_framebuffer;
    std::shared_ptr<ColorDescription> m_color;
    bool m_dirty = true;
    bool m_capturing = false;
    QMetaObject::Connection m_damaged;
};

} // namespace KWin
