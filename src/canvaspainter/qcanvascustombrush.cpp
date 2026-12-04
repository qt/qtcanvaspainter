// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// Qt-Security score:significant reason:default


#include "qcanvascustombrush.h"
#include "engine/qcpainterengineutils_p.h"
#include "qcanvascustombrush_p.h"
#include <QtCore/qdebug.h>
#include <QtCore/qpoint.h>
#include <QtCore/qrect.h>
#include <QtCore/qsize.h>
#include <QtGui/qcolor.h>
#include <QtGui/qmatrix4x4.h>
#include <QtGui/qtransform.h>

QT_BEGIN_NAMESPACE

/*!
    \class QCanvasCustomBrush
    \since 6.11
    \preliminary
    \brief QCanvasCustomBrush is a brush with custom shaders.
    \inmodule QtCanvasPainter

    QCanvasCustomBrush is a stroke, fill, and text brush with a custom
    fragment shader and, optionally, a custom vertex shader. A vertex shader
    alone is not enough. The shaders can declare their own uniforms and
    textures, which are set from C++ by name with setUniformValue() and
    setTexture(). Custom brush types with their own API can be created by
    subclassing QCanvasCustomBrush, see \l{Creating Brush Types}.

    The shaders are expected to be written in Vulkan-style GLSL, similarly to
    Qt Quick \l ShaderEffect shaders. They must always contain a \c QC_BRUSH
    statement. This makes available the built-in inputs and uniforms, the font
    texture, and a few helper functions.

    \section1 A Minimal Brush

    A fragment shader that fills with a pulsating color:

    \code
        #version 440

        QC_BRUSH

        uniform color color = "#ff0000"; // Color of the brush

        void main()
        {
            float pulse = 0.75 + 0.25 * sin(4.0 * qc_time);
            fragColor = pulse * color;
        }
    \endcode

    The brush is added to the project with the \l qt_add_canvas_brush CMake
    function. It bakes the shaders, generates a brush file (\c{.qcb}) that
    describes the brush, and optionally a C++ class for the brush:

    \code
        qt_add_canvas_brush(app PulseBrush
            FRAGMENT pulse.frag
            PREFIX /brushes
            GENERATE_CLASS
        )
    \endcode

    The brush is then used like any other brush, either through the generated
    class:

    \code
        #include "pulsebrush.h"

        PulseBrush brush;
        brush.setColor(Qt::blue);
        brush.setAnimationRunning(true); // qc_time increases
        painter->setFillStyle(brush);
        painter->fillRect(20, 20, 200, 100);
    \endcode

    or through the brush file:

    \code
        QCanvasCustomBrush brush(":/brushes/PulseBrush.qcb");
        brush.setUniformValue("color", QColor(Qt::blue));
    \endcode

    The brush file is a small JSON file, not a shader. It names the baked
    \c{.qsb} files of the brush and holds the default values of the uniforms,
    which the \c{.qsb} files do not contain, see \l qt_add_canvas_brush. The
    animation time does not advance until setAnimationRunning() is called
    with \c true.

    \section1 Brush Shaders

    Uniforms are declared at the global scope with
    \c{uniform <type> <name> [= <default>];}. The supported types are
    \c float, \c int, \c uint, \c bool, the vector types, \c mat2, \c mat3,
    \c mat4, arrays of them, and \c color. A \c color is a \c vec4 in the
    shader and a QColor in C++, and its default value can also be given as
    \c{"#RRGGBB"} or \c{"#AARRGGBB"}. A comment on the same line documents the
    uniform. Textures are declared as \c{uniform sampler2D <name>;}, at most
    four per brush. When a brush has both a vertex and a fragment shader, the
    uniforms of both are available in both shaders. The names cannot start
    with \c qc_ or \c gl_, or be names of GLSL built-in functions, such as
    \c distance or \c noise, which do not work with OpenGL.

    \code
        uniform color glowColor = "#ff9900"; // Color of the glow
        uniform float radius = 4.0;
        uniform vec2 center = vec2(0.5);
        uniform float weights[4];
        uniform sampler2D grain;
    \endcode

    The fragment shader implements \c main(), which writes the premultiplied
    color of the brush to \c fragColor. Antialiasing, clipping, global alpha,
    and color effects are applied to it afterwards. Before \c main() is
    called, the following inputs are set:

    \list
    \li \c{vec2 qc_position} - The position of the fragment in the user
        space.
    \li \c{vec2 qc_canvasPosition} - The position of the fragment in the
        logical coordinates of the canvas.
    \li \c{vec2 qc_objectPosition} - The position inside \c qc_bounds, from
        (0, 0) at the top-left corner to (1, 1) at the bottom-right corner.
    \li \c{vec2 qc_size} - The size of \c qc_bounds.
    \li \c{float qc_coverage} - The coverage of the fragment: the
        antialiasing of fills and strokes, or the glyph alpha of text. The
        color is multiplied by it after \c main(), which can change it.
    \li The stroke inputs, see \l{QCanvasCustomBrush#Brushes Along Strokes}
        {Brushes Along Strokes}.
    \endlist

    The inputs are global variables, so the other functions of the shader can
    use them too.

    A vertex shader also implements \c main(). Before it is called,
    \c{vec2 qc_position} is the position of the vertex in the user space, and
    \c main() can move it:

    \code
        #version 440

        QC_BRUSH

        void main()
        {
            qc_position.y += 5.0 * sin(qc_time + 0.05 * qc_position.x);
        }
    \endcode

    The inputs of the fragment shader stay in the coordinates of the shape
    before the move, while the clipping applies to the moved shape. Shapes
    drawn with a custom vertex shader are not culled, so the shader can also
    mirror them.

    \section1 Coordinates

    The positions, sizes and distances of the brush inputs are in the user
    space: the coordinates the shapes are drawn with, before the transform of
    the painter. A brush pattern thus moves, rotates and scales with the
    shape, like the built-in gradients do, and looks the same whether the path
    is drawn directly or from a path group. \c qc_canvasPosition is the
    position in the logical coordinates of the canvas instead, for patterns
    that stay in place on the canvas, and \c qc_canvasSize is the logical
    size of the canvas.

    \section1 Brushes Along Strokes

    When stroking, the shaders can use the position along the stroked path,
    for example to draw dashes or to animate progress along a curve:

    \code
        #version 440

        QC_BRUSH

        uniform float progress = 0.5;

        void main()
        {
            bool charged = qc_strokeDistance < progress * qc_strokeLength;
            fragColor = charged ? vec4(0.2, 1.0, 0.6, 1.0) : vec4(0.2, 0.2, 0.2, 1.0);
        }
    \endcode

    \c{float qc_strokeDistance} is the distance from the start of the
    subpath, in the user space, and \c{float qc_strokeLength} is the length
    of the subpath. The distance is negative in the start cap and larger than
    the length in the end cap. Closed subpaths start from their first point.
    For fills and text, both are zero. Under a skew or a non-uniform scale,
    the distances in the caps and joins are approximate.

    The shaders can also use the direction of the stroke and the position
    across it, for example to map an image along the stroke:

    \list
    \li \c{vec2 qc_strokeTangent} is the unit direction of the stroke, in
        the user space. In the caps, it is the direction of the line. At round and
        bevel joins, it turns from the direction of one segment to the next.
    \li \c{vec2 qc_strokeNormal} is the unit normal pointing to the
        right-hand side of the direction.
    \li \c{float qc_strokeAcross} is the position across the stroke, from -1 on
        the left edge to 1 on the right edge, along the normal. It is
        slightly beyond them in the antialiasing fringe. Under a skew or a
        non-uniform scale, it is measured perpendicular to the stroke on the
        canvas, so it is approximate along the normal.
    \endlist

    \code
        #version 440

        QC_BRUSH

        uniform sampler2D ribbon;
        uniform float tileLength = 64.0;

        void main()
        {
            vec2 uv = vec2(qc_strokeDistance / tileLength, qc_strokeAcross * 0.5 + 0.5);
            fragColor = texture(ribbon, uv);
        }
    \endcode

    All of them follow the direction in which the path was drawn, also when
    the winding of a subpath is changed for filling. For fills and text, the
    tangent is (1, 0), the normal is (0, 1), and across is zero.

    For plain dashes with caps, QCanvasPainter::setLineDash() is simpler.
    With a dash pattern, the distance is measured along the whole subpath, so
    that a brush continues over the dashes. On a closed subpath, the dash
    that continues over the first point keeps counting past the length.

    A custom vertex shader can use the stroke inputs too, as the values at
    the vertex, for example to move the vertices more along the stroke.

    The stroke inputs are calculated and passed only to the shaders that use
    them. A custom vertex shader forwards them, as \l qt_add_canvas_brush
    processes it together with the fragment shader. A vertex shader of
    another brush forwards only the inputs of that brush. If the fragment
    shader uses inputs that the vertex shader does not forward, a warning is
    printed, isValid() returns \c false, and the brush is not drawn.

    \note Dashes drawn by the shader do not get caps of their own: the line
    caps and joins are those of the stroke.

    \section1 User Uniforms and Textures

    The values of the uniforms and textures declared in the shaders are set
    with setUniformValue() and setTexture(). Instead of the \c uniform
    declarations described above, the shaders can also declare their uniforms
    explicitly in a uniform block using the \c QC_UNIFORMS macro. In that case,
    if both a vertex and a fragment shader are used, both must declare the same
    block. The uniforms are limited to 1024 bytes.

    \code
        QC_UNIFORMS {
            vec4 innerColor;
            vec4 outerColor;
            float radius;
            vec2 center;
            float weights[4];
        };
    \endcode

    With explicit declarations, up to four textures are declared with the
    \c QC_TEXTURE(index, name) macro, where \c index is from 0 to 3:

    \code
        QC_TEXTURE(0, noiseTexture);
    \endcode

    The names are the names used in the shader, and uniformNames() and
    textureNames() list them. Names of GLSL built-in functions are not
    allowed, like with loose declarations. The uniform values are converted to the shader
    types as follows:

    \table
    \header \li Shader type \li Accepted C++ types
    \row \li \c float \li \c float, \c double, \c int, or any type convertible
        to \c float
    \row \li \c int, \c uint, \c bool \li \c int, \c uint, \c bool
    \row \li \c vec2 \li QVector2D, QPointF, QPoint, QSizeF, QSize
    \row \li \c vec3 \li QVector3D, QColor (red, green, and blue, premultiplied
        with alpha), or a QString with a color name
    \row \li \c vec4 \li QVector4D, QColor (premultiplied with alpha), a QString
        with a color name, QRectF and QRect (x, y, width, height)
    \row \li \c ivec2 \li QPoint, QSize, and QPointF and QSizeF rounded to
        integers
    \row \li \c mat3 \li QTransform
    \row \li \c mat4 \li QMatrix4x4
    \row \li vectors and matrices \li A QVariantList of the components, matrices
        in column-major order.
    \row \li arrays \li A QVariantList or a list of one of the above element
        types.
    \endtable

    Like with Qt Quick \l ShaderEffect, colors are passed to the shader with
    premultiplied alpha.

    The textures are images added to the painter with
    QCanvasPainter::addImage(). Unset textures are bound to an empty texture.

    \section2 Texture Filtering

    The flags given to QCanvasPainter::addImage() define the sampling of the
    texture, the same way as for QCanvasImagePattern:

    \list
    \li QCanvasPainter::ImageFlag::RepeatX and
        QCanvasPainter::ImageFlag::RepeatY repeat the texture outside the
        [0, 1] texture coordinates. Otherwise the edge pixels are repeated.
    \li QCanvasPainter::ImageFlag::GenerateMipmaps generates mipmaps for the
        image, and the texture is sampled with trilinear filtering. Use it
        for detailed images, such as logos and normal maps, drawn smaller than
        their size. Without mipmaps they alias and get jagged edges. Mipmaps
        cost a third more memory, but nothing in the shader.
    \li QCanvasPainter::ImageFlag::Nearest uses the nearest pixel instead of
        interpolating between the pixels.
    \endlist

    The same image added with different flags is a different texture.

    \code
    QCanvasImage normals = painter->addImage(normalMap,
                                             QCanvasPainter::ImageFlag::GenerateMipmaps);
    brush.setTexture("normals", normals);
    \endcode

    The image of a QCanvasOffscreenCanvas, added with
    QCanvasPainter::addImage(), lets a brush use content drawn by the painter
    itself.

    \section1 Creating Brush Types

    The \c GENERATE_CLASS option of \l qt_add_canvas_brush generates a brush
    class with setters for the uniforms and textures. A subclass of
    QCanvasCustomBrush can also be written by hand, to provide a different
    API for the brush. The brush is a value type, and a subclass is sliced when it is
    converted to QCanvasBrush, for example by QCanvasPainter::setFillStyle().
    Therefore a subclass must not have data members of its own; all the state
    of the brush is stored into its uniforms and textures. The
    \c{Q_CANVAS_CUSTOM_BRUSH(Class)} macro verifies this at compile time.

    \code
        class GlowBrush : public QCanvasCustomBrush
        {
            Q_CANVAS_CUSTOM_BRUSH(GlowBrush)
        public:
            GlowBrush() : QCanvasCustomBrush(QStringLiteral(":/brushes/GlowBrush.qcb")) {}

            void setGlowColor(const QColor &color) { setUniformValue("glowColor", color); }
            void setGlowRadius(float radius) { setUniformValue("glowRadius", radius); }
        };
    \endcode

    \section1 Built-in Shader Inputs, Uniforms, and Helper Functions

    The \c QC_BRUSH statement is not a standard preprocessor directive. It is
    handled by qt_add_canvas_brush() at build time, before the shader is
    passed to the regular shader compilation pipeline. The statement is replaced
    by a block of GLSL source code that declares the shader inputs and outputs,
    the font texture sampler, a built-in uniform block, the \c QC_UNIFORMS and
    \c QC_TEXTURE macros, a set of helper functions, and the actual
    \c main() of the shader. The \c main() of the brush is renamed to
    \c qc_main(), and the actual \c main() sets the inputs, calls it, and
    then applies the coverage, clipping, global alpha, and color effects.

    This means that a custom brush shader does not declare these inputs,
    outputs, samplers, or uniforms itself. Except for \c fragColor, their names
    start with \c qc_, which the names of the user uniforms and textures
    cannot. Names starting with \c qc_ that are not documented here are
    internal, and they can change.

    \note The built-in uniform block is versioned. A shader baked against the
    includes of an incompatible Qt version is detected at run time, a warning
    is printed, and the brush is not drawn. Rebuild the shaders in that case.

    \section2 Built-in Uniforms

    Both vertex and fragment shaders have access to the following built-in
    uniforms:

    \list
    \li \c{float qc_time} - The animation time in seconds. It increases while
        isAnimationRunning() is \c true, and can be set with
        setAnimationTime(). The time advances once per frame, also when the
        brush is drawn several times during the frame.
    \li \c{vec4 qc_bounds} - The bounding rectangle of the current fill, stroke,
        or text, as (x, y, width, height), in the user space. For strokes,
        the bounds include half of the line width.
        Use it to make the brush adapt to the size and position of the shape.
    \li \c{int qc_drawType} - What is currently drawn: \c QC_DRAW_FILL,
        \c QC_DRAW_STROKE, or \c QC_DRAW_TEXT.
    \li \c{float qc_strokeWidth} - The line width of the current stroke. Zero
        for fills and text.
    \li \c{vec2 qc_canvasSize} - The size of the canvas in logical
        coordinates, the coordinates of \c qc_canvasPosition.
    \li \c{float qc_dpr} - The device pixel ratio of the render target.
    \li \c{float qc_fontAlphaMin}, \c{float qc_fontAlphaMax} - The signed
        distance field thresholds used when antialiasing glyphs.
    \endlist

    \section2 Vertex Shader Interface

    Before \c main() of a vertex shader is called, \c{vec2 qc_position} is
    the position of the vertex in the user space, and \c main() can move it.
    The stroke inputs, such as \c qc_strokeDistance, have the values of the
    vertex. The inputs of the fragment shader are forwarded automatically.

    \note Custom vertex shaders are less common. Most custom brushes use the
    built-in vertex shader in combination with a custom fragment shader.

    \note With a custom vertex shader, the fragment shader runs also when
    non-convex fills and strokes are drawn into the stencil buffer. The
    fragment shader should therefore not \c discard fragments.

    \section2 Fragment Shader Interface

    The \c main() of a fragment shader writes the color of the fragment to
    \c{out vec4 fragColor}, with premultiplied alpha. The inputs are
    described in \l{Brush Shaders}.

    The following helper functions are available:

    \list
    \li \c{float qc_sdfFontAlphaRaw()} - Returns the raw signed distance field
        value of the glyph, without antialiasing. Apply \c smoothstep()
        manually as needed, for example to create outlines and glows, with
        the thresholds \c qc_fontAlphaMin and \c qc_fontAlphaMax.
    \endlist

    A glow around text reaches outside of the glyphs, so the brush sets the
    coverage itself:

    \code
        #version 440

        QC_BRUSH

        uniform color glowColor = "#ff9900";

        void main()
        {
            float distance = qc_sdfFontAlphaRaw();
            vec4 glow = glowColor * smoothstep(0.2, qc_fontAlphaMin, distance);
            vec4 text = vec4(0.0, 0.0, 0.0, 1.0)
                    * smoothstep(qc_fontAlphaMin, qc_fontAlphaMax, distance);
            fragColor = mix(glow, text, text.a);
            qc_coverage = 1.0;
        }
    \endcode

    \section1 Adding the Shaders to the Project

    Shaders that are used with QCanvasCustomBrush must always be added to the
    application project via the \l qt_add_canvas_brush CMake function,
    provided by the Qt Canvas Painter package. It performs additional
    preprocessing at build time before internally invoking the standard \c
    qt_add_shaders(). qt_add_shaders() alone is not suitable for custom brush
    shaders.

    \note The shader code is translated to the following targets:
    GLSL \c{300 es}, \c 150, \c 130, HLSL \c{5.0}, and MSL \c{1.2}. There is
    currently no further configurability offered for this.

    \sa {Custom Brushes}, qt_add_canvas_brush, {Qt Canvas Painter - Gallery Example}
*/

// ***** QCanvasCustomBrushPrivate *****

QCanvasBrushPrivate *QCanvasCustomBrushPrivate::clone()
{
    // Note: The clock is shared on purpose.
    return new QCanvasCustomBrushPrivate(*this);
}

QCPaint QCanvasCustomBrushPrivate::createPaint(QCanvasPainter *) const
{
    QCPaint empty;
    return empty;
}

bool QCanvasCustomBrushPrivate::equals(const QCanvasBrushPrivate &other) const noexcept
{
    Q_ASSERT(other.type == type);
    const auto &bd = static_cast<const QCanvasCustomBrushPrivate &>(other);

    return QCanvasShaderParameters::operator==(bd);
}

// ***** QCanvasCustomBrush *****

QT_DEFINE_QESDP_SPECIALIZATION_DTOR(QCanvasCustomBrushPrivate)

QCanvasCustomBrush::QCanvasCustomBrush(QCanvasCustomBrushPrivate *p)
    : d(p)
{
}

void QCanvasCustomBrush::detach()
{
    if (d)
        d.detach();
}

/*!
    Constructs a default custom brush without shaders.
*/

QCanvasCustomBrush::QCanvasCustomBrush()
    : d(new QCanvasCustomBrushPrivate)
{
}

/*!
    \since 6.13

    Constructs a custom brush from \a brushFile, the path of a brush file
    (\c{.qcb}) generated by \l qt_add_canvas_brush. The brush uses the
    shaders of the brush file, and the uniforms get their default values.

    \sa fragmentShader(), vertexShader()
*/

QCanvasCustomBrush::QCanvasCustomBrush(const QString &brushFile)
    : d(new QCanvasCustomBrushPrivate)
{
    d->loadBrushFile(brushFile);
}

/*!
    \fn QCanvasCustomBrush::QCanvasCustomBrush(const QShader &fragmentShader)
    \fn QCanvasCustomBrush::QCanvasCustomBrush(const QShader &fragmentShader, const QShader &vertexShader)
    \since 6.13

    Constructs a custom brush using \a fragmentShader and the optional
    \a vertexShader. The uniforms start at zero, as their default values
    are only in the brush files.
*/

QCanvasCustomBrush::QCanvasCustomBrush(const QShader &fragmentShader)
    : QCanvasCustomBrush(fragmentShader, QShader())
{
}

QCanvasCustomBrush::QCanvasCustomBrush(const QShader &fragmentShader, const QShader &vertexShader)
    : d(new QCanvasCustomBrushPrivate)
{
    d->setShaders(fragmentShader, vertexShader);
}

/*!
    Destroys the custom brush.
*/

QCanvasCustomBrush::~QCanvasCustomBrush() = default;

QCanvasCustomBrush::QCanvasCustomBrush(const QCanvasCustomBrush &) = default;
QCanvasCustomBrush &QCanvasCustomBrush::operator=(const QCanvasCustomBrush &) = default;

QCanvasCustomBrush::operator QCanvasBrush() const
{
    return QCanvasBrushPrivate::create(d.get());
}

/*!
   Returns the custom brush as a QVariant.
*/

QCanvasCustomBrush::operator QVariant() const
{
    return QVariant::fromValue(*this);
}

/*!
    \fn bool QCanvasCustomBrush::operator!=(const QCanvasCustomBrush &lhs, const QCanvasCustomBrush &rhs)

    \return \c true if the custom brush \a lhs is different from \a rhs; \c false otherwise.

    \sa operator==()
*/

/*!
    \fn bool QCanvasCustomBrush::operator==(const QCanvasCustomBrush &lhs, const QCanvasCustomBrush &rhs)

    \return \c true if the custom brush \a lhs is equal to \a rhs; \c false otherwise.

    Brushes are equal when they use the same shaders, uniform values, and
    textures, and have the same animation running state. The current time of
    a running animation is not compared. Brushes with a running animation are
    equal only when they share it: one is a copy of the other, and neither has
    been started again or seeked with setAnimationTime() since.

    \sa operator!=()
*/
bool comparesEqual(const QCanvasCustomBrush &lhs, const QCanvasCustomBrush &rhs) noexcept
{
    auto *d = QCanvasCustomBrushPrivate::get(&lhs);
    auto *bd = QCanvasCustomBrushPrivate::get(&rhs);
    if (bd == d)
        return true;

    return d->equals(*bd);
}

#ifndef QT_NO_DEBUG_STREAM
/*!
  \internal
*/
QDebug operator<<(QDebug dbg, const QCanvasCustomBrush &brush)
{
    QDebugStateSaver saver(dbg);
    dbg.nospace() << "QCanvasCustomBrush(";
    if (brush.d->program) {
        dbg << "program=" << brush.d->program->id()
            << ", valid=" << brush.d->program->isValid()
            << ", uniforms=" << brush.uniformNames()
            << ", textures=" << brush.textureNames();
    }
    dbg << ')';
    return dbg;
}
#endif // QT_NO_DEBUG_STREAM

/*!
    \since 6.13

    Returns \c true if the brush has valid shaders that can be drawn.

    A brush is invalid when it has no shaders, a shader file could not be
    loaded, or a shader was built against an incompatible version of the
    custom brush shader interface.
*/

bool QCanvasCustomBrush::isValid() const
{
    return d->isValid();
}

/*!
    \since 6.13

    Returns the fragment shader of the brush.
*/

QShader QCanvasCustomBrush::fragmentShader() const
{
    return d->program ? d->program->fragmentShader() : QShader();
}

/*!
    \since 6.13

    Returns the vertex shader of the brush.
*/

QShader QCanvasCustomBrush::vertexShader() const
{
    return d->program ? d->program->vertexShader() : QShader();
}

/*!
    Returns true if the animation is running.
*/

bool QCanvasCustomBrush::isAnimationRunning() const
{
    return d->animationRunning;
}

/*!
    Sets the animation running state to \a running. When this is true, the
    shader uniform \c qc_time increases automatically, and can be used to get
    the current animation running time in the shader. Setting this to \c false
    pauses the animation, and setting it back to \c true resumes it from the
    same time.

    The time advances once per rendered frame. Copies of a running brush share
    the time, also when their other properties are modified, so the animation
    continues smoothly when the brush is set to the painter again. Pausing,
    resuming, or seeking with setAnimationTime() affects only this brush.

    \l QCanvasPainterItem and \l QCanvasPainterWidget automatically update
    again when a brush with a running animation was drawn, so the animation
    does not need to be driven by the application. Each of these frames is a
    full update: QCanvasPainterItemRenderer::synchronizeData() and
    QCanvasPainterWidget::paint() are called, so the other animations of the
    application can use the same frames.

    The default value is \c false.

    \sa setAnimationTime()
*/

void QCanvasCustomBrush::setAnimationRunning(bool running)
{
    if (d->animationRunning == running)
        return;
    detach();
    d->QCanvasShaderParameters::setAnimationRunning(running);
}

/*!
    \since 6.13

    Returns the animation time of the brush in seconds, the value of the
    \c qc_time shader uniform. When the animation is running, this is the time
    of the most recently rendered frame.

    \sa setAnimationTime(), setAnimationRunning()
*/

qreal QCanvasCustomBrush::animationTime() const
{
    return d->animationTime();
}

/*!
    \since 6.13

    Sets the animation time of the brush to \a seconds, the value of the
    \c qc_time shader uniform. When the animation is running, it continues
    from this time.

    To drive the animation from the application instead, for example to
    synchronize several brushes, stop the animation with
    setAnimationRunning(false) and set the time for each frame:

    \code
        brush.setAnimationRunning(false);
        ...
        brush.setAnimationTime(elapsedSeconds);
        painter->setFillStyle(brush);
    \endcode

    \sa animationTime(), setAnimationRunning()
*/

void QCanvasCustomBrush::setAnimationTime(qreal seconds)
{
    detach();
    d->QCanvasShaderParameters::setAnimationTime(seconds);
}

/*!
    \since 6.13

    Returns the names of the uniforms of the shaders.

    \sa setUniformValue(), uniformValue()
*/

QList<QByteArray> QCanvasCustomBrush::uniformNames() const
{
    QList<QByteArray> names;
    if (d->program) {
        for (const QCanvasShaderProgram::Uniform &u : d->program->uniforms())
            names.append(u.name);
    }
    return names;
}

/*!
    \since 6.13

    Sets the value of the uniform \a name to \a value. Returns \c true on
    success, and \c false if the shaders do not have a uniform called \a name,
    or if \a value cannot be converted to the type of the uniform.

    See \l{User Uniforms and Textures} for the supported types.

    \sa uniformValue(), uniformNames()
*/

bool QCanvasCustomBrush::setUniformValue(QByteArrayView name, const QVariant &value)
{
    const QCanvasShaderProgram::Uniform *u = d->program ? d->program->uniform(name) : nullptr;
    if (!u) {
        qWarning() << "QCanvasCustomBrush: No uniform called" << name;
        return false;
    }
    detach();
    if (!d->writeUniform(*u, value)) {
        qWarning() << "QCanvasCustomBrush: Cannot set uniform" << name << "to" << value;
        return false;
    }
    return true;
}

/*!
    \overload
    \since 6.13

    Sets the color uniform \a name to \a value.
*/

bool QCanvasCustomBrush::setUniformValue(QByteArrayView name, Qt::GlobalColor value)
{
    return setUniformValue(name, QColor(value));
}

/*!
    \since 6.13

    Returns the value of the uniform \a name. The returned value has the
    natural C++ type of the shader type, for example QVector4D for \c vec4,
    also when the value was set as a QColor. Arrays are returned as a
    QVariantList.

    Returns an invalid QVariant if there is no uniform called \a name.

    \sa setUniformValue()
*/

QVariant QCanvasCustomBrush::uniformValue(QByteArrayView name) const
{
    const QCanvasShaderProgram::Uniform *u = d->program ? d->program->uniform(name) : nullptr;
    return u ? d->readUniform(*u) : QVariant();
}

/*!
    \since 6.13

    Returns the names of the textures of the shaders, declared as
    \c{uniform sampler2D} or with \c QC_TEXTURE.

    \sa setTexture()
*/

QList<QByteArray> QCanvasCustomBrush::textureNames() const
{
    QList<QByteArray> names;
    if (d->program) {
        for (const QCanvasShaderProgram::Texture &t : d->program->textures())
            names.append(t.name);
    }
    return names;
}

/*!
    \since 6.13

    Sets the texture \a name to \a image. The image must have been added to
    the painter that draws with the brush. Returns \c false if the shaders do
    not have a texture called \a name.

    \sa texture(), textureNames(), QCanvasPainter::addImage()
*/

bool QCanvasCustomBrush::setTexture(QByteArrayView name, const QCanvasImage &image)
{
    const QCanvasShaderProgram::Texture *t = d->program ? d->program->texture(name) : nullptr;
    if (!t) {
        qWarning() << "QCanvasCustomBrush: No texture called" << name;
        return false;
    }
    detach();
    d->textures[t->index] = image;
    return true;
}

/*!
    \since 6.13

    Returns the image set as texture \a name, or a null image if there is no
    such texture.

    \sa setTexture()
*/

QCanvasImage QCanvasCustomBrush::texture(QByteArrayView name) const
{
    const QCanvasShaderProgram::Texture *t = d->program ? d->program->texture(name) : nullptr;
    return t ? d->textures[t->index] : QCanvasImage();
}

/*!
    \macro Q_CANVAS_CUSTOM_BRUSH(Class)
    \relates QCanvasCustomBrush
    \since 6.13

    Verifies at compile time that \a Class inherits QCanvasCustomBrush and
    has no data members. Place it in the class declaration. Class templates
    are not checked.
*/

QT_END_NAMESPACE
