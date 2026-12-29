/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// The accent for what marks a choice: the user may choose any colour here, and a yellow one on a light card is not seen.
// Moved towards black or white until it stands out from the card (3 to 1)

import QtQuick
import org.kde.kirigami as Kirigami

Look {
    function luminance(colour) {
        const part = value => value <= 0.04045 ? value / 12.92 : Math.pow((value + 0.055) / 1.055, 2.4);
        return 0.2126 * part(colour.r) + 0.7152 * part(colour.g) + 0.0722 * part(colour.b);
    }
    function contrast(one, other) {
        const a = luminance(one), b = luminance(other);
        return (Math.max(a, b) + 0.05) / (Math.min(a, b) + 0.05);
    }
    readonly property color edge: {
        const card = Kirigami.ColorUtils.linearInterpolation(ground, "white", dark ? 0.2 : 0.6);
        let colour = accent;
        for (let i = 1; i <= 12 && contrast(colour, card) < 3.1; ++i) {
            colour = Kirigami.ColorUtils.linearInterpolation(accent, dark ? "white" : "black", i * 0.06);
        }
        return colour;
    }
}
