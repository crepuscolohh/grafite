import QtQuick
import QtQuick.Controls.Basic
import Grafite 1.0

Menu {
    id: control
    padding: 5
    // Largo quanto la voce più lunga: la lunghezza dei testi cambia da lingua a lingua.
    contentWidth: {
        let widest = 0
        for (let i = 0; i < count; ++i)
            widest = Math.max(widest, itemAt(i) ? itemAt(i).implicitWidth : 0)
        return Math.min(widest, 420)
    }
    background: Rectangle { implicitWidth: 230; color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
    delegate: Entry {}
}
