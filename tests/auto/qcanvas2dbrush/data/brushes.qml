// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

import QtQuick
import QtCanvas2D

Item {
    id: root
    width: 100
    height: 100

    property string mode
    property url imageUrl
    property url secondImageUrl
    property string absoluteBrush
    property bool animate: true
    property int paintCount: 0
    property real brushTime: -1
    // Brushes kept over the paints, with their own animations
    property custombrush2d timeBrush
    property custombrush2d pausedBrush
    property var results: ({})

    function createBrush(ctx, r) {
        if (mode === "file") {
            const brush = ctx.createCustomBrush(":/brushes/SolidBrush.qcb");
            r.valid = brush.isValid();
            r.uniformNames = brush.uniformNames();
            r.textureNames = brush.textureNames();
            r.animationRunning = brush.animationRunning;
            r.setColor = brush.setUniformValue("baseColor", "#00ff00");
            r.color = brush.uniformValue("baseColor");
            r.setOffset = brush.setUniformValue("offset", Qt.point(1, 2));
            r.offset = brush.uniformValue("offset");
            r.setOffsetArray = brush.setUniformValue("offset", [3, 4]);
            r.offsetArray = brush.uniformValue("offset");
            r.setWeights = brush.setUniformValue("weights", [0.25, 0.5]);
            r.weights = brush.uniformValue("weights");
            // QML points and sizes are rounded for an ivec2
            r.setCells = brush.setUniformValue("cells", Qt.point(2.4, 3.6));
            r.cells = brush.uniformValue("cells");
            r.setCellsSize = brush.setUniformValue("cells", Qt.size(5, 6));
            r.cellsSize = brush.uniformValue("cells");
            r.setUnknown = brush.setUniformValue("unknown", 1.0);
            r.relativeValid = ctx.createCustomBrush("../brushes/SolidBrush.qcb").isValid();
            // Only brush files
            r.qsbValid = ctx.createCustomBrush(":/brushes/SolidBrush.frag.qsb").isValid();
            r.missingValid = ctx.createCustomBrush(":/brushes/Missing.qcb").isValid();
            r.urlValid = ctx.createCustomBrush(Qt.resolvedUrl("../brushes/SolidBrush.qcb")).isValid();
            r.absoluteValid = ctx.createCustomBrush(absoluteBrush).isValid();
            return brush;
        }
        if (mode === "retry") {
            // Missing in the first paint, copied in place before the second
            const brush = ctx.createCustomBrush(absoluteBrush);
            r.valid = brush.isValid();
            return brush;
        }
        if (mode === "loading") {
            ctx.fillStyle = "magenta";
            ctx.fillRect(0, 0, width, height);
            // The image never loads, so the brush draws nothing
            const brush = ctx.createCustomBrush(":/brushes/TextureBrush.qcb");
            r.setTexture = brush.setTexture("source", ctx.createPattern("image://pending/x", "repeat"));
            return brush;
        }
        if (mode === "keptTexture") {
            // The texture is set to the property, which must not compare
            // equal to the brush without the texture
            if (!timeBrush.isValid())
                timeBrush = ctx.createCustomBrush(":/brushes/TextureBrush.qcb");
            r.setTexture = timeBrush.setTexture("source", ctx.createPattern(imageUrl, "repeat"));
            return timeBrush;
        }
        if (mode === "texture") {
            const brush = ctx.createCustomBrush(":/brushes/TextureBrush.qcb");
            r.textureNames = brush.textureNames();
            r.setTexture = brush.setTexture("source", ctx.createPattern(imageUrl, "repeat"));
            return brush;
        }
        if (mode === "animation") {
            if (!timeBrush.isValid()) {
                timeBrush = ctx.createCustomBrush(":/brushes/TimeBrush.qcb");
                pausedBrush = ctx.createCustomBrush(":/brushes/TimeBrush.qcb");
                pausedBrush.setAnimationTime(1);
            }
            // The kept brush has the animation state of the previous paint
            r.animationRunning = timeBrush.animationRunning;
            root.brushTime = timeBrush.animationTime;
            timeBrush.animationRunning = animate;
            // Brushes from the same file do not share the animation
            pausedBrush.setAnimationRunning(false);
            r.pausedTime = pausedBrush.animationTime;
            const created = ctx.createCustomBrush(":/brushes/TimeBrush.qcb");
            r.created = [created.animationRunning, created.animationTime];
            ctx.fillStyle = pausedBrush;
            ctx.fillRect(0, 0, 10, 10);
            ctx.fillStyle = created;
            ctx.fillRect(0, 10, 10, 10);
            return timeBrush;
        }
        return undefined;
    }

    Canvas2D {
        id: canvas
        objectName: "canvas"
        anchors.fill: parent
        fillColor: "black"

        onPaint: {
            root.paintCount++;
            const ctx = getContext("2d");
            let r = {};
            if (root.mode === "properties") {
                // The setters of 6.12 and the properties
                const linear = ctx.createLinearGradient(0, 0, 10, 0);
                linear.setStartPosition(1, 2);
                linear.setEndPosition(Qt.point(3, 4));
                r.linear = [linear.startPosition, linear.endPosition];
                linear.startPosition = Qt.point(5, 6);
                r.linearChanged = linear.startPosition;
                const shadow = ctx.createBoxShadow(0, 0, 10, 10);
                shadow.setRadius(2);
                shadow.blur = 3;
                shadow.color = "red";
                shadow.topLeftRadius = 4;
                r.shadow = [shadow.radius, shadow.blur, shadow.color, shadow.topLeftRadius,
                            shadow.boundingRect()];
                const grid = ctx.createGridPattern(0, 0, 8, 8);
                grid.cellSize = Qt.size(4, 5);
                grid.lineColor = "blue";
                r.grid = [grid.cellSize, grid.lineColor];
                const brush = ctx.createCustomBrush(":/brushes/SolidBrush.qcb");
                brush.animationRunning = true;
                brush.animationTime = 2;
                r.brush = [brush.animationRunning, brush.animationTime];
                root.results = r;
                return;
            }
            if (root.mode === "seek") {
                // Seeking a running animation of a brush kept in a property
                timeBrush = ctx.createCustomBrush(":/brushes/TimeBrush.qcb");
                timeBrush.animationRunning = true;
                timeBrush.animationTime = 5;
                r.propertyTime = timeBrush.animationTime;
                timeBrush.setAnimationTime(7);
                r.setterTime = timeBrush.animationTime;
                root.results = r;
                return;
            }
            if (root.mode === "styles") {
                // The getters return the style in use, also after restore()
                const brush = ctx.createCustomBrush(":/brushes/SolidBrush.qcb");
                brush.setUniformValue("baseColor", "#0000ff");
                ctx.fillStyle = "red";
                ctx.strokeStyle = "red";
                ctx.fillStyle = brush;
                ctx.strokeStyle = brush;
                r.fill = typeof ctx.fillStyle;
                r.stroke = typeof ctx.strokeStyle;
                ctx.save();
                ctx.fillStyle = "red";
                ctx.strokeStyle = "red";
                r.savedFill = ctx.fillStyle;
                ctx.restore();
                r.restoredFill = typeof ctx.fillStyle;
                r.restoredStroke = typeof ctx.strokeStyle;
                // Neither a color nor a brush, ignored
                ctx.fillStyle = {};
                r.invalidFill = typeof ctx.fillStyle;
                ctx.fillStyle = ctx.fillStyle;
                ctx.strokeStyle = ctx.strokeStyle;
                ctx.fillRect(0, 0, 50, 100);
                ctx.lineWidth = 20;
                ctx.beginPath();
                ctx.moveTo(75, 0);
                ctx.lineTo(75, 100);
                ctx.stroke();
                // A color again
                ctx.fillStyle = brush;
                ctx.fillStyle = "#00ff00";
                r.colorFill = ctx.fillStyle;
                root.results = r;
                return;
            }
            if (root.mode === "filtering") {
                // The same image without and with mipmaps, minified 8 times
                const sharp = ctx.createCustomBrush(":/brushes/CenterBrush.qcb");
                r.setSharp = sharp.setTexture("source", ctx.createPattern(root.imageUrl, "repeat"));
                ctx.fillStyle = sharp;
                ctx.fillRect(0, 0, 32, 32);
                const smooth = ctx.createCustomBrush(":/brushes/CenterBrush.qcb");
                r.setSmooth = smooth.setTexture("source", ctx.createPattern(root.imageUrl, "repeat",
                                                                            { mipmaps: true }));
                ctx.fillStyle = smooth;
                ctx.fillRect(50, 0, 32, 32);
                // Two pixels magnified, without and with smoothing
                const nearest = ctx.createCustomBrush(":/brushes/TextureBrush.qcb");
                nearest.setTexture("source", ctx.createPattern(root.secondImageUrl, "no-repeat",
                                                               { smoothing: false }));
                ctx.fillStyle = nearest;
                ctx.fillRect(0, 50, 100, 25);
                const linear = ctx.createCustomBrush(":/brushes/TextureBrush.qcb");
                linear.setTexture("source", ctx.createPattern(root.secondImageUrl, "no-repeat"));
                ctx.fillStyle = linear;
                ctx.fillRect(0, 75, 100, 25);
                root.results = r;
                return;
            }
            if (root.mode === "restore") {
                // Brushes differing only in their textures
                const blue = ctx.createCustomBrush(":/brushes/TextureBrush.qcb");
                blue.setTexture("source", ctx.createPattern(root.imageUrl, "repeat"));
                ctx.fillStyle = blue;
                ctx.save();
                const red = ctx.createCustomBrush(":/brushes/TextureBrush.qcb");
                red.setTexture("source", ctx.createPattern(root.secondImageUrl, "repeat"));
                ctx.fillStyle = red;
                ctx.fillRect(0, 0, 50, 100);
                ctx.restore();
                ctx.fillRect(50, 0, 50, 100);
                root.results = r;
                return;
            }
            if (root.mode === "frame") {
                // Horizontal line drawn to the left, so the left side is down
                ctx.strokeStyle = ctx.createCustomBrush(":/brushes/FrameBrush.qcb");
                ctx.lineWidth = 40;
                ctx.beginPath();
                ctx.moveTo(90, 50);
                ctx.lineTo(10, 50);
                ctx.stroke();
                root.results = r;
                return;
            }
            ctx.fillStyle = root.createBrush(ctx, r);
            ctx.fillRect(0, 0, width, height);
            root.results = r;
        }

        Component.onCompleted: {
            if (root.mode === "texture" || root.mode === "keptTexture"
                    || root.mode === "filtering" || root.mode === "restore")
                loadImage(root.imageUrl);
            if (root.mode === "filtering" || root.mode === "restore")
                loadImage(root.secondImageUrl);
        }
        onImageLoaded: requestPaint()
    }
}
