// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

import QtQuick
import QtCanvas2D

// A 40x40 canvas scaled 4 times: red on the left half, blue on the top right
// and green on the bottom right.
Item {
    id: root
    width: 200
    height: 200

    property int paintCount: 0
    property alias canvas: canvas

    Item {
        width: 40
        height: 40
        scale: 4
        transformOrigin: Item.TopLeft

        Canvas2D {
            id: canvas
            width: 40
            height: 40
            fillColor: "white"
            onPaint: {
                ++root.paintCount;
                const ctx = getContext("2d");
                ctx.fillStyle = "red";
                ctx.fillRect(0, 0, 20, 40);
                // Keeps the scale to the texture
                ctx.setTransform(1, 0, 0, 1, 0, 0);
                ctx.fillStyle = "blue";
                ctx.fillRect(20, 0, 20, 20);
                ctx.fillStyle = "lime";
                ctx.fillRect(20, 20, 20, 20);
            }
        }
    }
}
