import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: win
    visible: true
    width: 1000
    height: 640
    title: "Main"
    font.pixelSize: 16

    //===================== STATE / UTILS =====================
    property int  currentIndex: -1
    readonly property var  cur: (currentIndex >= 0 && fileModel) ? fileModel.get(currentIndex) : null
    readonly property bool hasSelection: currentIndex >= 0 && !!cur
    readonly property bool isProcessing: !!cur && !!cur.state && cur.state !== ""

    function humanBytes(a_bytes) {
        if (a_bytes === undefined || a_bytes === null) return "0 B"
        if (a_bytes < 1024) return a_bytes + " B"
        const t_units = ["B","KB","MB","GB","TB","PB"]
        let t_value = a_bytes, t_i = 0
        while (t_value >= 1024 && t_i < t_units.length - 1) { t_value /= 1024; t_i++ }
        return t_value.toFixed(1) + " " + t_units[t_i]
    }

    // file:// URL builder
    function toFileUrl(a_path) {
        if (!a_path) return ""
        let t = String(a_path).replace(/\\/g, "/")
        if (Qt.platform.os === "windows") {
            if (/^[a-zA-Z]:\//.test(t)) return "file:///" + t
            if (t.startsWith("//"))      return "file:" + t
            return "file:///" + t
        }
        if (!t.startsWith("/")) t = "/" + t
        return "file://" + t
    }

    // зрізаємо службові суфікси (.unpacked.bmp, .packed.barch)
    function basePath(a_path) {
        if (!a_path) return ""
        let t = String(a_path)
        const t_tails = [".unpacked.bmp", ".packed.barch"]
        let t_changed = true
        while (t_changed) {
            t_changed = false
            for (let k of t_tails) {
                if (t.toLowerCase().endsWith(k)) {
                    t = t.slice(0, -k.length)
                    t_changed = true
                }
            }
        }
        return t
    }

    // URL -> локальний шлях для FolderDialog.selectedFolder
    function fileUrlToLocalPath(a_url) {
        let s = String(a_url || "")
        if (s.startsWith("file:///"))      s = s.slice(8)
        else if (s.startsWith("file://"))  s = s.slice(7)
        else if (s.startsWith("file:/"))   s = s.slice(6)
        else if (s.startsWith("file:"))    s = s.slice(5)
        try { s = decodeURIComponent(s) } catch (e) {}
        if (Qt.platform.os === "windows" && /^\/[A-Za-z]:\//.test(s))
            s = s.slice(1)
        return s
    }

    // чи можна показати прев’ю у вбудованому Image
    function isPreviewableExt(a_ext) {
        const t = String(a_ext || "").toLowerCase()
        return t === "png" || t === "jpg" || t === "jpeg" || t === "bmp"
    }

    //===================== ACTIONS =====================
    Action {
        id: actOpenDir
        text: "Змінити…"
        shortcut: StandardKey.Open
        onTriggered: {
            if (fileModel && fileModel.directory)
                folderDialog.currentFolder = win.toFileUrl(fileModel.directory)
            folderDialog.open()
        }
    }
    Action {
        id: actRefresh
        text: "Оновити"
        shortcut: "F5"
        onTriggered: fileModel && fileModel.refresh()
    }
    Action {
        id: actQuit
        text: "Вихід"
        shortcut: StandardKey.Quit
        onTriggered: Qt.quit()
    }
    Action {
        id: actProcess
        text: "Кодувати/Розкодувати"
        enabled: hasSelection && !isProcessing
        shortcut: "Enter"
        onTriggered: fileModel && fileModel.process(currentIndex)
    }
    Action {
        id: actOpenExternal
        text: "Відкрити вихідний файл"
        enabled: hasSelection && cur && cur.path
        onTriggered: { if (cur && cur.path) Qt.openUrlExternally(toFileUrl(cur.path)) }
    }

    //===================== DIALOGS / CONNECTIONS =====================
    FolderDialog {
        id: folderDialog
        title: "Оберіть директорію"
        onAccepted: chooseFolderAccepted()
    }

    function chooseFolderAccepted() {
        const t_local = fileUrlToLocalPath(folderDialog.selectedFolder)
        if (fileModel) fileModel.setDirectory(t_local)
        lv.currentIndex  = -1
        win.currentIndex = -1
    }

    Component {
        id: errorDialogComponent
        Dialog {
            id: err
            modal: true
            title: "Помилка"
            standardButtons: Dialog.Ok
            property string message: ""
            contentItem: ColumnLayout {
                spacing: 12
                Layout.preferredWidth: 480
                Label { text: err.message; wrapMode: Text.Wrap; Layout.fillWidth: true }
            }
        }
    }
    Loader { id: errorLoader }
    Connections {
        target: fileModel
        function onErrorOccurred(a_message) {
            errorLoader.sourceComponent = errorDialogComponent
            errorLoader.item.message = a_message
            errorLoader.item.open()
        }
    }

    //===================== UI: TOP/BOTTOM =====================
    header: ToolBar {
        spacing: 8
        anchors.margins: 8
        contentItem: RowLayout {
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            anchors.fill: parent

            Label {
                text: "Директорія:"
                font.bold: true
                Layout.alignment: Qt.AlignVCenter
            }
            TextField {
                id: dirField
                text: fileModel ? fileModel.directory : ""
                readOnly: true
                selectByMouse: true
                Layout.fillWidth: true
                Layout.minimumWidth: 240
                Layout.alignment: Qt.AlignVCenter
            }
            ToolButton { action: actOpenDir; Layout.alignment: Qt.AlignVCenter }
            ToolSeparator { }
            ToolButton { action: actRefresh; Layout.alignment: Qt.AlignVCenter }
            ToolButton { action: actQuit;    Layout.alignment: Qt.AlignVCenter }
        }
    }

    footer: Frame {
        padding: 6
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                padding: 3
                elide: Text.ElideRight
                text: hasSelection
                      ? (cur.name + " — " + win.humanBytes(cur.bytes) + " — " + (cur.state || "Готово"))
                      : "Готово"
            }
            BusyIndicator {
                running: isProcessing
                visible: running
                Layout.alignment: Qt.AlignVCenter
            }
        }
    }

    //===================== MAIN LAYOUT =====================
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 8

        SplitView {
            id: split
            Layout.fillWidth: true
            Layout.fillHeight: true

            //----- LEFT: FILE LIST -----
            Frame {
                SplitView.preferredWidth: 480
                SplitView.minimumWidth: 320
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 8

                    Label { text: "Файли"; font.pixelSize: 18 }

                    ListView {
                        id: lv
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        model: fileModel
                        currentIndex: -1
                        spacing: 6
                        keyNavigationWraps: false
                        highlight: Rectangle { color: "transparent" }

                        delegate: FileRowDelegate {
                            currentModelItem: model
                            onClickedRow: {
                                lv.currentIndex = index
                                win.currentIndex = index
                            }
                            onDoubleClickedRow: actProcess.trigger()
                        }

                        Keys.onReturnPressed: actProcess.trigger()
                        Keys.onEnterPressed:  actProcess.trigger()
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Button { action: actProcess }
                        Item { Layout.fillWidth: true }
                        Button { action: actOpenExternal }
                    }
                }
            }

            //----- RIGHT: PREVIEW -----
            Frame {
                SplitView.minimumWidth: 360
                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 8

                    Label { text: "Попередній перегляд"; font.pixelSize: 18 }

                    Rectangle {
                        id: previewBox
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 8
                        color: "#f7f7f7"
                        border.color: "#dddddd"
                        clip: true

                        readonly property string previewPath: {
                            if (!cur) return ""
                            return isPreviewableExt(cur.ext) ? cur.path : ""
                        }
                        readonly property url previewUrl: previewPath ? win.toFileUrl(previewPath) : ""

                        Item {
                            id: imgPage
                            anchors.fill: parent

                            Image {
                                id: img
                                anchors.fill: parent
                                fillMode: Image.PreserveAspectFit
                                asynchronous: true
                                cache: false
                                smooth: false
                                mipmap: false
                                sourceSize.width:  imgPage.width
                                sourceSize.height: imgPage.height
                                source: previewBox.previewUrl || ""
                            }

                            Text {
                                anchors.centerIn: parent
                                text: hasSelection ? "Немає прев’ю" : "Оберіть файл"
                                visible: !previewBox.previewUrl || img.status === Image.Error || img.status === Image.Null
                                opacity: 0.5
                                font.pixelSize: win.font.pixelSize
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }
            }
        }
    }

    //===================== COMPONENTS =====================
    component FileRowDelegate: Rectangle {
        id: row

        property var currentModelItem: model

        signal clickedRow()
        signal doubleClickedRow()

        width: ListView.view ? ListView.view.width : 400
        height: 56
        radius: 10
        color: (ma.containsMouse || ListView.isCurrentItem) ? "#eaf3ff" : "#ffffff"
        border.width: 1
        border.color: "#e5e5e5"

        RowLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 12

            Label {
                text: row.currentModelItem.name
                elide: Text.ElideMiddle
                Layout.fillWidth: true
                font.pixelSize: 16
                ToolTip.visible: ma.containsMouse
                ToolTip.text: row.currentModelItem.name
            }
            Label {
                text: win.humanBytes(row.currentModelItem.bytes)
                horizontalAlignment: Text.AlignRight
                font.family: "Consolas"
                font.pixelSize: 15
                opacity: 0.8
            }
        }

        MouseArea {
            id: ma
            anchors.fill: parent
            hoverEnabled: true
            onClicked: row.clickedRow()
            onDoubleClicked: row.doubleClickedRow()
        }
    }
}

