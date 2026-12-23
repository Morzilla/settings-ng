/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// What KWin's colour correction makes of a colour (its shader colorblindnesscorrection.frag, in linear light), for the
// samples to choose by. Colours are [red, green, blue], 0 to 1.

const toLms = [[17.8824, 43.5161, 4.11935], [3.45565, 27.1554, 3.86714], [0.0299566, 0.184309, 1.46709]];
const fromLms = [[0.0809444479, -0.130504409, 0.116721066], [-0.0102485335, 0.0540193266, -0.113614708], [-0.000365296938, -0.00412161469, 0.693511405]];
// what is seen without one kind of cone: red, green, blue
const defects = [
    [[0, 2.02344, -2.52581], [0, 1, 0], [0, 0, 1]],
    [[1, 0, 0], [0.494207, 0, 1.24827], [0, 0, 1]],
    [[1, 0, 0], [0, 1, 0], [-0.395913, 0.801109, 0]],
];
// what is lost of the red goes to the green and the blue
const shift = [[0, 0, 0], [0.7, 1, 0], [0.7, 0, 1]];
const same = [[1, 0, 0], [0, 1, 0], [0, 0, 1]];

function times(a, b) {
    return a.map(row => b[0].map((_, column) => row.reduce((sum, value, i) => sum + value * b[i][column], 0)));
}
function mix(a, b, factor) {
    return a.map((row, i) => row.map((value, j) => value + factor * b[i][j]));
}

export function correction(kind, strength) {
    if (kind === 3) {
        const grey = [0.2126, 0.7152, 0.0722];
        return same.map(row => row.map((value, j) => value * (1 - strength) + grey[j] * strength));
    }
    const seen = times(fromLms, times(defects[kind] ?? same, toLms));
    return mix(same, times(shift, mix(same, seen, -1)), strength);
}

// null: it cannot be undone (all greys)
export function inverse(m) {
    const minor = (i, j) => {
        const rows = [0, 1, 2].filter(n => n !== i), columns = [0, 1, 2].filter(n => n !== j);
        return m[rows[0]][columns[0]] * m[rows[1]][columns[1]] - m[rows[0]][columns[1]] * m[rows[1]][columns[0]];
    };
    const size = m[0][0] * minor(0, 0) - m[0][1] * minor(0, 1) + m[0][2] * minor(0, 2);
    if (Math.abs(size) < 0.02) {
        return null;
    }
    return [0, 1, 2].map(i => [0, 1, 2].map(j => ((i + j) % 2 ? -1 : 1) * minor(j, i) / size));
}

function apply(m, colour) {
    return m.map(row => Math.min(1, Math.max(0, row.reduce((sum, value, i) => sum + value * colour[i], 0))));
}

// The colour to draw so that it is seen as "kind" would make it, while "active" (-1: none) is already at work on the screen
export function sample(colour, kind, strength, active) {
    const light = apply(correction(kind, strength), colour.map(value => Math.pow(value, 2.2)));
    const undo = active >= 0 ? inverse(correction(active, strength)) : null;
    return (undo ? apply(undo, light) : light).map(value => Math.pow(value, 1 / 2.2));
}
