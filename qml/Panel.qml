import IVX.Catalog

// Nina Live's search has no card. This page is where its settings are (IVI Core makes that panel), and says whether it works.
Content {
    id: panel
    readonly property string reached: panel.model.state.link ?? ""
    line: reached === "well" ? qsTr("Works") : reached === "unreachable" ? qsTr("Not reached") : reached === "refused" ? qsTr("Refused") : ""

    Text {
        objectName: "search.what"
        text: qsTr("Ask Nina to look something up. What she looks up goes to Google.")
    }
    Trouble {
        objectName: "search.trouble"
        visible: text !== ""
        text: panel.reached === "unreachable" ? qsTr("The last search had no answer.")
            : panel.reached === "refused" ? qsTr("Google refused the last search.") : ""
    }
}
