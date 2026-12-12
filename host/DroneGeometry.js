.pragma library

// Each shell section is [z, half width, center y, half height].
function shell(sections, exponent = 3.2) {
    const sides = 32
    const rings = subdivide(sections, 3).map(section => {
        const ring = []
        for (let side = 0; side < sides; ++side) {
            const angle = side * 2 * Math.PI / sides
            const x = Math.cos(angle)
            const y = Math.sin(angle)
            ring.push(Qt.vector3d(section[1] * Math.sign(x) * Math.pow(Math.abs(x), 2 / exponent),
                                  section[2] + section[3] * Math.sign(y) * Math.pow(Math.abs(y), 2 / exponent),
                                  section[0]))
        }
        return ring
    })
    return loft(rings)
}

// Profile coordinates run along Z. Rotate 90 degrees about X for Y-axis details.
// Flutes are aligned with the axis and kept within the authored outer radius.
function revolved(profile, sides = 40, flutes = 0, fluteDepth = 0) {
    return loft(profile.map(section => {
        const ring = []
        for (let side = 0; side < sides; ++side) {
            const angle = 2 * Math.PI * side / sides
            const radius = section[1] - fluteDepth * (1 - Math.cos(angle * flutes)) / 2
            ring.push(Qt.vector3d(radius * Math.cos(angle), radius * Math.sin(angle), section[0]))
        }
        return ring
    }))
}

function blade(handedness) {
    // Span, chord-center sweep, half chord, half thickness, and blade pitch.
    const sections = [[5, 0, 3.1, 1.2, 33], [10, 0.6, 4.0, 1.28, 30],
                      [20, 0, 7.0, 1.21, 24], [30, -1.1, 8.2, 1.08, 18],
                      [42, -3.9, 7.3, 0.88, 13], [51, -8.5, 5.0, 0.58, 9],
                      [55.6, -11.0, 2.9, 0.36, 7], [57.4, -13, 0.55, 0.15, 6]]
    const stations = subdivide(sections, 3)
    return loft(stations.map(section => {
        const pitch = handedness * section[4] * Math.PI / 180
        const ring = []
        for (let i = 0; i < 20; ++i) {
            const angle = i * Math.PI / 10
            const chord = Math.cos(angle) * section[2]
            const thickness = Math.sin(angle) * section[3] * (1 + 0.28 * handedness * Math.cos(angle))
            ring.push(Qt.vector3d(handedness * section[1] +
                                  chord * Math.cos(pitch) - thickness * Math.sin(pitch),
                                  chord * Math.sin(pitch) + thickness * Math.cos(pitch), section[0]))
        }
        return ring
    }))
}

function subdivide(sections, steps) {
    const samples = []
    for (let i = 0; i < sections.length - 1; ++i) {
        const a = sections[Math.max(0, i - 1)]
        const b = sections[i]
        const c = sections[i + 1]
        const d = sections[Math.min(i + 2, sections.length - 1)]
        for (let j = 0; j < steps; ++j) {
            const t = j / steps
            const section = [b[0] + (c[0] - b[0]) * t]
            for (let k = 1; k < b.length; ++k) {
                const value = b[k] + 0.5 * t * (c[k] - a[k] + t *
                    (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k] + t * (3 * (b[k] - c[k]) - a[k] + d[k])))
                section.push(Math.min(Math.max(value, Math.min(b[k], c[k])), Math.max(b[k], c[k])))
            }
            samples.push(section)
        }
    }
    samples.push(sections[sections.length - 1])
    return samples
}

function loft(rings) {
    const positions = []
    const normals = []
    const indexes = []
    const end = rings.length - 1
    const sides = rings[0].length

    for (let row = 0; row <= end; ++row) {
        for (let i = 0; i < sides; ++i) {
            const j = (i + 1) % sides
            const tangent = rings[row][j].minus(rings[row][(i + sides - 1) % sides])
            const axial = rings[Math.min(row + 1, end)][i].minus(rings[Math.max(row - 1, 0)][i])
            positions.push(rings[row][i])
            normals.push(tangent.crossProduct(axial).normalized())
            if (row < end) {
                const current = row * sides
                const next = current + sides
                indexes.push(current + i, current + j, next + j, current + i, next + j, next + i)
            }
        }
    }

    // The flat caps have separate vertices to keep their lighting distinct from the rounded sides.
    for (const row of [0, end]) {
        const start = positions.length
        for (const vertex of rings[row]) {
            positions.push(vertex)
            normals.push(Qt.vector3d(0, 0, row === 0 ? -1 : 1))
        }
        for (let i = 1; i < sides - 1; ++i) {
            if (row === 0)
                indexes.push(start, start + i + 1, start + i)
            else
                indexes.push(start, start + i, start + i + 1)
        }
    }
    return { positions, normals, indexes }
}
