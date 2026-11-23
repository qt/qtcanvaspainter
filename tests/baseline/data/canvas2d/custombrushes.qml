// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

import QtQuick
import QtCanvas2D

// The custom brushes of testCustomBrushes in canvaspainting_cpptests.cpp,
// drawn the same with Canvas2D. The brush files are built into the scene
// grabber.
Rectangle {
    height: 800
    width: 800
    color: "white"

    Canvas2D {
        id: canvas
        anchors.fill: parent
        alphaBlending: true
        fillColor: "white"

        Component.onCompleted: {
            loadImage("../shared/pattern1.png");
            loadImage("../shared/ramp.png");
        }
        onImageLoaded: requestPaint()

        // The checkers of the C++ tests
        function drawCheckers(ctx) {
            ctx.fillStyle = "#dfdfdf";
            ctx.beginPath();
            for (let y = 0; y < height; y += 20) {
                for (let x = 0; x < width; x += 20) {
                    ctx.rect(x, y, 10, 10);
                    ctx.rect(x + 10, y + 10, 10, 10);
                }
            }
            ctx.fill();
        }

        onPaint: {
            const ctx = getContext("2d");
            drawCheckers(ctx);
            ctx.textAlign = "left";
            ctx.textBaseline = "middle";
            ctx.font = "bold 56px sans-serif";

            // Stripes in the bounds of the shapes: fills, transformed, stroked and text
            const stripes = ctx.createCustomBrush(":/brushes/stripebrush.qcb");
            stripes.setUniformValue("color1", Qt.rgba(1, 140 / 255, 0, 1));
            stripes.setUniformValue("color2", Qt.rgba(110 / 255, 40 / 255, 160 / 255, 1));
            stripes.setUniformValue("stripes", 6);
            stripes.setUniformValue("angle", 0.7);
            ctx.fillStyle = stripes;
            ctx.strokeStyle = stripes;
            ctx.fillRect(30, 30, 160, 160);
            ctx.save();
            ctx.translate(310, 110);
            ctx.rotate(0.3);
            ctx.beginPath();
            ctx.roundRect(-80, -60, 160, 120, 20);
            ctx.fill();
            ctx.restore();
            ctx.lineWidth = 18;
            ctx.lineCap = "round";
            ctx.beginPath();
            ctx.moveTo(440, 60);
            ctx.bezierCurveTo(560, 0, 480, 200, 590, 170);
            ctx.stroke();
            ctx.fillText("Ab", 640, 110);

            // Rings of a palette texture over a repeated tile, with the
            // defaults of the brush file and with other values
            const tile = ctx.createPattern("../shared/pattern1.png", "repeat");
            const palette = ctx.createPattern("../shared/ramp.png", "no-repeat");
            const textures = ctx.createCustomBrush(":/brushes/texturebrush.qcb");
            textures.setTexture("tile", tile);
            textures.setTexture("palette", palette);
            ctx.fillStyle = textures;
            ctx.beginPath();
            ctx.circle(110, 300, 75);
            ctx.fill();
            const tinted = ctx.createCustomBrush(":/brushes/texturebrush.qcb");
            tinted.setTexture("tile", tile);
            tinted.setTexture("palette", palette);
            tinted.setUniformValue("tint", Qt.rgba(1, 200 / 255, 200 / 255, 1));
            tinted.setUniformValue("rings", 5);
            tinted.setUniformValue("center", Qt.point(0.2, 0.3));
            tinted.setUniformValue("tileSize", 16);
            ctx.fillStyle = tinted;
            ctx.fillRect(220, 225, 160, 150);
            ctx.save();
            ctx.translate(420, 225);
            ctx.scale(2, 1);
            ctx.fillRect(0, 0, 80, 150);
            ctx.restore();
            const rings = ctx.createCustomBrush(":/brushes/texturebrush.qcb");
            rings.setTexture("tile", tile);
            rings.setTexture("palette", palette);
            rings.setUniformValue("showTile", false);
            ctx.fillStyle = rings;
            ctx.fillText("Ring", 600, 300);

            // Colors of the canvas positions, continuous across the shapes,
            // with a fixed animation time, global alpha and a clip
            const canvasBrush = ctx.createCustomBrush(":/brushes/canvasbrush.qcb");
            canvasBrush.setAnimationTime(1.5);
            ctx.fillStyle = canvasBrush;
            ctx.fillRect(30, 410, 160, 160);
            ctx.beginPath();
            ctx.circle(290, 490, 80);
            ctx.fill();
            ctx.save();
            ctx.globalAlpha = 0.5;
            ctx.fillRect(390, 410, 160, 160);
            ctx.restore();
            ctx.save();
            ctx.setClipRect(580, 440, 190, 100);
            ctx.beginPath();
            ctx.circle(675, 490, 80);
            ctx.fill();
            ctx.restore();

            // Waves of the vertices of strokes and text, with the amplitude
            // shared by the vertex and fragment shaders
            const waves = ctx.createCustomBrush(":/brushes/wavebrush.qcb");
            waves.setUniformValue("amplitude", 10);
            ctx.fillStyle = waves;
            ctx.strokeStyle = waves;
            ctx.lineWidth = 50;
            ctx.lineCap = "butt";
            ctx.beginPath();
            ctx.moveTo(30, 640);
            for (let x = 40; x <= 380; x += 10)
                ctx.lineTo(x, 640);
            ctx.stroke();
            ctx.lineWidth = 8;
            ctx.lineCap = "round";
            ctx.beginPath();
            ctx.moveTo(30, 720);
            for (let x = 40; x <= 380; x += 10)
                ctx.lineTo(x, 720);
            ctx.stroke();
            ctx.fillText("Waves", 420, 640);

            // A brush that draws outside the glyphs
            const glow = ctx.createCustomBrush(":/glowbrush.qcb");
            glow.setUniformValue("textColor", Qt.rgba(20 / 255, 20 / 255, 120 / 255, 1));
            ctx.fillStyle = glow;
            ctx.fillText("Glow", 420, 730);
        }
    }
}
