import QtQuick

Canvas {
    id: plot
    required property var points
    required property int column
    required property real limit
    property var axisColors: ["#60debf", "#ecb778", "#93aeff"]
    onPointsChanged: requestPaint()
    onLimitChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const left = 38
        const right = width - 11
        const top = 9
        const bottom = height - 19
        if (right <= left || bottom <= top)
            return

        ctx.font = "10px sans-serif"
        ctx.textAlign = "right"
        ctx.textBaseline = "middle"
        for (let i = 0; i <= 4; ++i) {
            const y = top + (bottom - top) * i / 4
            ctx.strokeStyle = i === 2 ? "#4b5f70" : "#293c4c"
            ctx.beginPath()
            ctx.moveTo(left, y)
            ctx.lineTo(right, y)
            ctx.stroke()
            ctx.fillStyle = "#a6b9c9"
            ctx.fillText(String(limit * (1 - i / 2)), left - 6, y)
        }

        ctx.textAlign = "center"
        for (let i = 0; i <= 5; ++i) {
            const x = left + (right - left) * i / 5
            ctx.strokeStyle = "#293c4c"
            ctx.beginPath()
            ctx.moveTo(x, top)
            ctx.lineTo(x, bottom)
            ctx.stroke()
            ctx.fillStyle = "#a6b9c9"
            ctx.fillText(i === 5 ? "0 s" : String(i * 2 - 10), x, bottom + 11)
        }

        ctx.save()
        ctx.beginPath()
        ctx.rect(left, top, right - left, bottom - top)
        ctx.clip()
        const axes = ["x", "y", "z"]
        for (let axis = 0; axis < 3; ++axis) {
            ctx.lineWidth = 1.4
            ctx.strokeStyle = axisColors[axis]
            ctx.beginPath()
            for (let i = 0; i < points.length; ++i) {
                const point = points[i]
                const x = right - (right - left) * point[0] / 10
                const y = top + (bottom - top) * (1 - point[column][axes[axis]] / limit) / 2
                if (i === 0 || points[i - 1][0] - point[0] > 0.25)
                    ctx.moveTo(x, y)
                else
                    ctx.lineTo(x, y)
            }
            ctx.stroke()
        }
        ctx.restore()
    }
}
