import QtQuick

// Text in libadwaita's type scale. Set "style" to "body", "caption", "heading",
// "title-1", "title-2" or "title-4"; "dim" fades it like .dim-label.
Text {
    id: label

    property string style: "body"
    property bool dim: false

    color: label.dim ? Adw.dimFg : Adw.windowFg
    font.family: Adw.fontFamily
    font.pointSize: {
        switch (label.style) {
        case "caption":
            return Adw.captionSize;
        case "title-1":
            return Adw.title1Size;
        case "title-2":
            return Adw.title2Size;
        case "title-4":
            return Adw.title4Size;
        default:
            return Adw.bodySize;
        }
    }
    font.weight: {
        switch (label.style) {
        case "heading":
        case "title-4":
            return Font.Bold;
        case "title-1":
        case "title-2":
            return Font.ExtraBold;
        default:
            return Font.Normal;
        }
    }
    wrapMode: Text.Wrap
    elide: Text.ElideRight
    textFormat: Text.PlainText
    verticalAlignment: Text.AlignVCenter
}
