pragma Singleton

import QtQuick

// Every colour, size and duration of the interface comes from here.
QtObject {
    id: theme

    readonly property bool dark: App.settings.theme === "auto"
        ? Application.styleHints.colorScheme === Qt.Dark
        : App.settings.theme === "dark"
    readonly property real scale: App.settings.uiScale

    // Surfaces
    readonly property color window: dark ? "#161618" : "#F5F5F7"
    readonly property color sidebar: dark ? "#1C1C1F" : "#ECECEF"
    readonly property color card: dark ? "#212124" : "#FFFFFF"
    readonly property color control: dark ? "#2F2F34" : "#E9E9ED"
    readonly property color controlHover: dark ? "#3A3A40" : "#DFDFE4"
    readonly property color controlPressed: dark ? "#44444B" : "#D4D4DA"
    readonly property color raised: dark ? "#5A5A62" : "#FFFFFF"
    readonly property color separator: dark ? "#2C2C30" : "#E6E6EA"

    // Text
    readonly property color text: dark ? "#F4F4F6" : "#1B1B1E"
    readonly property color textSecondary: dark ? "#A3A3AC" : "#63636B"

    // Meaning
    readonly property color accent: App.settings.accent
    readonly property color accentText: luminance(accent) > 0.45 ? "#1B1B1E" : "#FFFFFF"
    readonly property color good: dark ? "#3CCB7F" : "#1E9E5A"
    readonly property color warning: dark ? "#F2B544" : "#B4770A"
    readonly property color danger: dark ? "#FF6B60" : "#CF3A2F"

    // Rarities, close to the colours of the game but readable on our surfaces
    readonly property var rarity: ({
        "": text,
        "normal": text,
        "magic": dark ? "#9BA3FF" : "#4650C8",
        "rare": dark ? "#F0D860" : "#8A6A00",
        "unique": dark ? "#E08A4A" : "#A9500F"
    })

    // The card of an item for sale, close to the one in the game in both themes
    readonly property var game: ({
        "surface": "#0F0F13",
        "label": "#98958F",
        "value": "#FFFFFF",
        "augmented": "#8F8FFF",
        "modifier": "#8F8FFF",
        "range": "#7C7CB8",
        "fire": "#FF6A5C",
        "cold": "#6FA8F0",
        "lightning": "#FFD84A",
        "chaos": "#E05AB8",
        "enchant": "#B9B9FF",
        "rune": "#B9B9FF",
        "crafted": "#B9B9FF",
        "fractured": "#C9B47C",
        "desecrated": "#8FCB6B",
        "corrupted": "#FF5A4F",
        "normal": "#D2D2D2",
        "magic": "#8F8FFF",
        "rare": "#FFF27A",
        "unique": "#E08A4A",
        "gem": "#35B8AE",
        "currency": "#C2B592"
    })

    readonly property var accentChoices: [
        "#3D7EFF", "#7C5CFF", "#D6459B", "#E5484D", "#E8833A", "#C9A227", "#2E9E6B", "#6E7580"
    ]

    // Spacing follows a 4 px grid.
    readonly property int xs: px(4)
    readonly property int s: px(8)
    readonly property int m: px(12)
    readonly property int l: px(16)
    readonly property int xl: px(24)
    readonly property int xxl: px(32)

    readonly property int radiusS: px(6)
    readonly property int radiusM: px(8)
    readonly property int radiusL: px(12)
    readonly property int controlHeight: px(32)

    readonly property int fontSmall: px(12)
    readonly property int fontBody: px(13)
    readonly property int fontTitle: px(15)
    readonly property int fontLarge: px(24)
    readonly property string fontFamily: inter.status === FontLoader.Ready
        ? inter.font.family : Application.font.family

    readonly property int fast: App.settings.reduceMotion ? 0 : 120
    readonly property int normal: App.settings.reduceMotion ? 0 : 180

    property FontLoader inter: FontLoader {
        source: "qrc:/fonts/InterVariable.ttf"
    }

    function px(value: real): int {
        return Math.round(value * scale);
    }

    // Relative luminance, as WCAG defines it.
    function luminance(c: color): real {
        const linear = v => v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4);
        return 0.2126 * linear(c.r) + 0.7152 * linear(c.g) + 0.0722 * linear(c.b);
    }
}
