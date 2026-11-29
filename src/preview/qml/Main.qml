import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Dialogs
import QtQuick.Layouts
import BgEngine
import BgEnginePreview

// The BgEngine settings window. Left: a live preview. Right: pick a wallpaper,
// tweak a few plain-language options, press "Set as wallpaper".
// Developer tools (raw shader files, shader modes, exact FPS) live under Advanced.
ApplicationWindow {
    id: window

    readonly property url defaultVertexShader: "qrc:/bgengine/shaders/fullscreen.vert.qsb"
    readonly property url defaultFragmentShader: "qrc:/bgengine/shaders/shadertoy.frag.qsb"
    readonly property url defaultPostProcessShader: "qrc:/bgengine/shaders/postprocess.frag.qsb"

    // Everything the preview shows and "Set as wallpaper" saves
    property string sourceMode: "shader"
    property string shaderMode: "shadertoy"
    property url imageSource: ""
    property url videoSource: ""
    property url vertexShaderSource: defaultVertexShader
    property url fragmentShaderSource: defaultFragmentShader
    property url postProcessShaderSource: defaultPostProcessShader
    property int fpsCap: 60
    property bool postProcessEnabled: false
    property bool mouseUniforms: true
    property real effectOpacity: 1.0
    property int fillMode: Image.PreserveAspectCrop

    // Gallery selection
    property var gallery: []
    property string selectedKey: ""
    property string selectedName: ""
    property string selectedAuthor: ""
    property var pendingItem: null
    property bool busy: false
    property int thumbnailRevision: 0

    // Compared against what was last applied, to nudge people to press the button
    readonly property string stateKey: JSON.stringify([
        sourceMode, shaderMode, String(imageSource), String(videoSource), String(vertexShaderSource),
        String(fragmentShaderSource), String(postProcessShaderSource), fpsCap, postProcessEnabled,
        mouseUniforms, effectOpacity, fillMode])
    property string appliedKey: ""
    readonly property bool dirty: stateKey !== appliedKey

    // Status message under the button: kind is "ok", "error" or "info"
    property string statusKind: ""
    property string statusText: ""
    property string statusDetails: ""
    property bool detailsOpen: false

    property bool advancedOpen: false

    readonly property bool showsMedia: sourceMode !== "shader"

    readonly property color pageColor: "#14151b"
    readonly property color cardColor: "#1d1f28"
    readonly property color raisedColor: "#262935"
    readonly property color mutedText: "#9ba1b5"
    readonly property color accentColor: "#6f5ce6" // white text on it passes WCAG AA

    width: 1240
    height: 780
    minimumWidth: 1000
    minimumHeight: 640
    visible: true
    title: "BgEngine"
    color: pageColor

    Material.theme: Material.Dark
    Material.accent: accentColor
    Material.primary: accentColor
    Material.background: pageColor

    // ---------------------------------------------------------------- logic

    function showStatus(kind, text, details) {
        statusKind = kind
        statusText = text
        statusDetails = details || ""
        detailsOpen = false
    }

    function showApplierResult() {
        showStatus(applier.lastApplySucceeded ? "ok" : "error", applier.lastMessage, applier.lastDetails)
    }

    function fileName(url) {
        const text = decodeURIComponent(String(url))
        return text.substring(text.lastIndexOf("/") + 1)
    }

    function lowerUrl(url) {
        return String(url).toLowerCase()
    }

    function isImage(url) {
        return /\.(png|jpg|jpeg|webp|bmp|gif|avif|heif|svg|svgz|tif|tiff)$/.test(lowerUrl(url))
    }

    function isVideo(url) {
        return /\.(mp4|webm|mkv|mov|m4v|avi)$/.test(lowerUrl(url))
    }

    function select(key, name, author) {
        selectedKey = key
        selectedName = name
        selectedAuthor = author
        thumbnailTimer.restart()
    }

    function selectGalleryItem(item) {
        if (busy) {
            return
        }

        if (item.kind === "image") {
            imageSource = item.source
            sourceMode = "image"
            select(item.source, item.name, item.author)
        } else if (item.kind === "video") {
            videoSource = item.source
            sourceMode = "video"
            select(item.source, item.name, item.author)
        } else if (String(item.source).startsWith("file:")) {
            // Compiling blocks for a moment; let the "Preparing" overlay paint first.
            pendingItem = item
            busy = true
            compileTimer.restart()
        } else {
            useShader(item, item.source)
        }
    }

    function useShader(item, compiledUrl) {
        fragmentShaderSource = compiledUrl
        vertexShaderSource = defaultVertexShader
        shaderMode = "shadertoy"
        sourceMode = "shader"
        select(item.source, item.name, item.author)
    }

    function useOwnFile(url) {
        if (isImage(url)) {
            imageSource = url
            sourceMode = "image"
        } else if (isVideo(url)) {
            videoSource = url
            sourceMode = "video"
        } else {
            showStatus("error", "That file isn't a picture or video BgEngine can show.")
            return
        }
        select(String(url), fileName(url), "")
    }

    // Advanced: raw .frag/.vert/.qsb files, same behaviour as the old preview tool
    function importShaderFile(url) {
        const text = lowerUrl(url)
        if (text.endsWith(".vert") || text.endsWith(".frag")) {
            busy = true
            const compiled = applier.compileShader(url)
            busy = false
            if (compiled.toString().length === 0) {
                showApplierResult()
                return
            }
            url = compiled
        }

        const shaderText = lowerUrl(url)
        if (shaderText.endsWith(".vert.qsb")) {
            vertexShaderSource = url
            shaderMode = "standard"
        } else if (shaderText.endsWith(".qsb")) {
            fragmentShaderSource = url
        } else {
            showStatus("error", "Shader files need to end in .frag, .vert or .qsb.")
            return
        }
        sourceMode = "shader"
        select(String(url), fileName(url).replace(/\.qsb$/, ""), "")
    }

    function applyWallpaper() {
        const ok = applier.apply(sourceMode, shaderMode, imageSource, videoSource,
                                 vertexShaderSource, fragmentShaderSource, postProcessShaderSource,
                                 fpsCap, postProcessEnabled, mouseUniforms, effectOpacity, fillMode)
        showApplierResult()
        if (ok) {
            appliedKey = stateKey
        }
    }

    // Windows: the window doubles as settings for the running wallpaper, so start from it.
    function loadCurrentConfig() {
        const saved = applier.currentConfig()
        if (!saved.sourceMode) {
            return false
        }

        sourceMode = saved.sourceMode
        shaderMode = saved.shaderMode
        imageSource = saved.imageSource
        videoSource = saved.videoSource
        vertexShaderSource = saved.vertexShader || defaultVertexShader
        fragmentShaderSource = saved.fragmentShader || defaultFragmentShader
        postProcessShaderSource = saved.postProcessShader || defaultPostProcessShader
        fpsCap = saved.fpsCap
        postProcessEnabled = saved.postProcessEnabled
        mouseUniforms = saved.mouseUniforms
        effectOpacity = saved.effectOpacity
        fillMode = saved.fillMode
        return true
    }

    // Highlight the gallery tile that matches the loaded settings
    function syncSelection() {
        for (const item of gallery) {
            const matches = (item.kind === "shader" && sourceMode === "shader"
                             && item.compiledSource === String(fragmentShaderSource))
                || (item.kind === "image" && sourceMode === "image" && item.source === String(imageSource))
                || (item.kind === "video" && sourceMode === "video" && item.source === String(videoSource))
            if (matches) {
                select(item.source, item.name, item.author)
                return
            }
        }

        const custom = sourceMode === "image" ? imageSource : sourceMode === "video" ? videoSource : fragmentShaderSource
        select(String(custom), fileName(custom).replace(/\.qsb$/, ""), "")
    }

    function tileColor(name, shift) {
        let hash = 0
        for (let i = 0; i < name.length; ++i) {
            hash = (hash * 31 + name.charCodeAt(i)) % 360
        }
        return Qt.hsla(((hash + shift) % 360) / 360, 0.55, 0.42, 1)
    }

    onStateKeyChanged: {
        if (statusKind === "ok") {
            statusText = ""
        }
    }

    Component.onCompleted: {
        gallery = applier.galleryItems()
        const loaded = loadCurrentConfig()
        syncSelection()
        if (loaded) {
            appliedKey = stateKey
        }
    }

    PreviewApplier {
        id: applier
    }

    Timer {
        id: compileTimer
        interval: 50
        onTriggered: {
            const item = window.pendingItem
            const compiled = applier.compileShader(item.source)
            window.busy = false
            if (compiled.toString().length === 0) {
                window.showApplierResult()
                return
            }
            window.useShader(item, compiled)
        }
    }

    // Once a wallpaper has been on screen for a moment, keep a snapshot as its tile picture.
    Timer {
        id: thumbnailTimer
        interval: 1500
        onTriggered: {
            const key = window.selectedKey
            if (key.length === 0 || window.busy || applier.thumbnailUrl(key).toString().length > 0) {
                return
            }
            preview.grabToImage(function(result) {
                if (applier.saveThumbnail(result.image, key)) {
                    window.thumbnailRevision++
                }
            }, Qt.size(384, 216))
        }
    }

    FileDialog {
        id: mediaDialog
        title: "Choose a picture or video"
        fileMode: FileDialog.OpenFile
        nameFilters: [
            "Pictures and videos (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.avif *.heif *.svg *.tif *.tiff *.mp4 *.webm *.mkv *.mov *.m4v *.avi)",
            "Pictures (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.avif *.heif *.svg *.tif *.tiff)",
            "Videos (*.mp4 *.webm *.mkv *.mov *.m4v *.avi)"
        ]
        onAccepted: window.useOwnFile(selectedFile)
    }

    FileDialog {
        id: shaderDialog
        title: "Open a shader file"
        fileMode: FileDialog.OpenFile
        nameFilters: [
            "Shader files (*.frag *.vert *.qsb)",
            "GLSL / Shadertoy sources (*.frag *.vert)",
            "Qt shader binaries (*.qsb)"
        ]
        onAccepted: window.importShaderFile(selectedFile)
    }

    // ---------------------------------------------------------------- pieces

    component SectionTitle: Label {
        Layout.fillWidth: true
        Layout.topMargin: 22
        font.pixelSize: 12
        font.weight: Font.DemiBold
        font.capitalization: Font.AllUppercase
        font.letterSpacing: 1.2
        color: window.mutedText
    }

    component Hint: Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font.pixelSize: 12
        color: window.mutedText
    }

    component ChoiceButton: Button {
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        checkable: true
        highlighted: checked
        flat: !checked
        font.capitalization: Font.MixedCase
    }

    component SettingSwitch: RowLayout {
        id: settingRow
        property alias text: title.text
        property alias hint: hintLabel.text
        property alias checked: toggle.checked
        signal toggled(bool checked)

        Layout.fillWidth: true
        spacing: 12

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Label {
                id: title
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }
            Hint {
                id: hintLabel
                visible: text.length > 0
            }
        }
        Switch {
            id: toggle
            onToggled: settingRow.toggled(checked)
        }
    }

    component GalleryTile: AbstractButton {
        id: tile
        required property var modelData
        readonly property bool selected: window.selectedKey === modelData.source
        readonly property url thumbnail: modelData.kind === "image"
            ? modelData.source
            : (window.thumbnailRevision >= 0 ? applier.thumbnailUrl(modelData.source) : "")

        Layout.fillWidth: true
        Layout.preferredWidth: 1
        implicitHeight: thumb.height + names.implicitHeight + 8
        hoverEnabled: true
        enabled: !window.busy
        onClicked: window.selectGalleryItem(modelData)

        ToolTip.visible: hovered && modelData.author.length > 0
        ToolTip.delay: 600
        ToolTip.text: modelData.name + " by " + modelData.author

        contentItem: Item {
            Rectangle {
                id: thumb
                width: parent.width
                height: width * 9 / 16
                radius: 10
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: window.tileColor(tile.modelData.name, 0) }
                    GradientStop { position: 1; color: window.tileColor(tile.modelData.name, 70) }
                }

                Image {
                    anchors.fill: parent
                    source: tile.thumbnail
                    fillMode: Image.PreserveAspectCrop
                    sourceSize.width: 384
                    asynchronous: true
                    cache: false
                }

                // Rounds the corners of the picture above
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: -6
                    radius: 16
                    color: "transparent"
                    border.width: 6
                    border.color: window.cardColor
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 6
                    radius: 4
                    color: "#99000000"
                    width: kindLabel.implicitWidth + 10
                    height: kindLabel.implicitHeight + 4
                    Label {
                        id: kindLabel
                        anchors.centerIn: parent
                        font.pixelSize: 10
                        font.weight: Font.DemiBold
                        text: tile.modelData.kind === "shader" ? "ANIMATED"
                            : tile.modelData.kind === "video" ? "VIDEO" : "PICTURE"
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    radius: 10
                    color: "transparent"
                    border.width: tile.selected ? 3 : (tile.hovered ? 1 : 0)
                    border.color: tile.selected ? window.accentColor : "#66ffffff"
                }

                Rectangle {
                    visible: tile.selected
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 6
                    width: 22
                    height: 22
                    radius: 11
                    color: window.accentColor
                    Label {
                        anchors.centerIn: parent
                        text: "✓"
                        font.pixelSize: 13
                        font.bold: true
                        color: "white"
                    }
                }
            }

            ColumnLayout {
                id: names
                anchors.top: thumb.bottom
                anchors.topMargin: 6
                width: parent.width
                spacing: 0
                Label {
                    Layout.fillWidth: true
                    text: tile.modelData.name
                    elide: Text.ElideRight
                    font.weight: Font.Medium
                }
                Label {
                    Layout.fillWidth: true
                    text: tile.modelData.author.length > 0 ? "by " + tile.modelData.author : " "
                    elide: Text.ElideRight
                    font.pixelSize: 12
                    color: window.mutedText
                }
            }
        }
    }

    // ---------------------------------------------------------------- layout

    RowLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 20

        // Live preview
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            Label {
                text: "BgEngine"
                font.pixelSize: 26
                font.weight: Font.DemiBold
            }
            Label {
                Layout.topMargin: -10
                text: "Live, animated wallpapers for your desktop."
                color: window.mutedText
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                Item {
                    id: previewFrame
                    readonly property real aspect: 16 / 9
                    width: Math.min(parent.width, parent.height * aspect)
                    height: width / aspect
                    anchors.centerIn: parent

                    BgEngineView {
                        id: preview
                        anchors.fill: parent
                        sourceMode: window.sourceMode
                        shaderMode: window.shaderMode
                        imageSource: window.imageSource
                        videoSource: window.videoSource
                        vertexShader: window.vertexShaderSource
                        fragmentShader: window.fragmentShaderSource
                        postProcessShader: window.postProcessShaderSource
                        fpsCap: window.fpsCap
                        postProcessEnabled: window.postProcessEnabled
                        mouseUniforms: window.mouseUniforms
                        effectOpacity: window.effectOpacity
                        fillMode: window.fillMode
                    }

                    // Name of what's showing, over a soft fade
                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 90
                        visible: window.selectedName.length > 0
                        gradient: Gradient {
                            GradientStop { position: 0; color: "#00000000" }
                            GradientStop { position: 1; color: "#b0000000" }
                        }
                        Column {
                            anchors.left: parent.left
                            anchors.bottom: parent.bottom
                            anchors.margins: 18
                            spacing: 2
                            Label {
                                text: window.selectedName
                                font.pixelSize: 20
                                font.weight: Font.DemiBold
                                color: "white"
                            }
                            Label {
                                visible: window.selectedAuthor.length > 0
                                text: "by " + window.selectedAuthor
                                color: "#d0d4e4"
                            }
                        }
                    }

                    Rectangle {
                        anchors.fill: parent
                        visible: window.busy
                        color: "#b0000000"
                        Column {
                            anchors.centerIn: parent
                            spacing: 12
                            BusyIndicator {
                                anchors.horizontalCenter: parent.horizontalCenter
                                running: window.busy
                            }
                            Label {
                                text: "Preparing wallpaper..."
                                color: "white"
                            }
                        }
                    }

                    // Rounded corners for the preview
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: -12
                        radius: 26
                        color: "transparent"
                        border.width: 12
                        border.color: window.pageColor
                    }
                }
            }

            Hint {
                horizontalAlignment: Text.AlignHCenter
                text: window.dirty
                    ? "This is a preview. Press “Set as wallpaper” to put it on your desktop."
                    : "This is what's on your desktop right now."
            }

            // Look options, right under the picture they change
            Rectangle {
                Layout.fillWidth: true
                radius: 16
                color: window.cardColor
                implicitHeight: lookRow.implicitHeight + 36

                RowLayout {
                    id: lookRow
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 28

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        spacing: 8

                        SectionTitle {
                            Layout.topMargin: 0
                            text: "Smoothness"
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            ChoiceButton {
                                text: "Power saver"
                                checked: window.fpsCap === 30
                                onClicked: window.fpsCap = 30
                            }
                            ChoiceButton {
                                text: "Smooth"
                                checked: window.fpsCap === 60
                                onClicked: window.fpsCap = 60
                            }
                            ChoiceButton {
                                text: "Ultra"
                                checked: window.fpsCap === 120
                                onClicked: window.fpsCap = 120
                            }
                        }
                        Hint {
                            text: window.fpsCap === 30 ? "Easy on battery and graphics, slightly less fluid."
                                : window.fpsCap === 60 ? "Fluid motion on most screens. A good default."
                                : window.fpsCap === 120 ? "For 120 Hz or faster screens. Uses more power."
                                : "Custom: " + window.fpsCap + " frames per second (see Advanced)."
                        }
                    }

                    // Brightness for animated wallpapers
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        visible: !window.showsMedia
                        spacing: 8

                        SectionTitle {
                            Layout.topMargin: 0
                            text: "Brightness"
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Slider {
                                Layout.fillWidth: true
                                from: 0.2
                                to: 1
                                stepSize: 0.05
                                value: window.effectOpacity
                                onMoved: window.effectOpacity = value
                            }
                            Label {
                                Layout.preferredWidth: 44
                                horizontalAlignment: Text.AlignRight
                                text: Math.round(window.effectOpacity * 100) + "%"
                                color: window.mutedText
                            }
                        }
                        Hint {
                            text: "Turn it down if the wallpaper makes icons hard to read."
                        }
                    }

                    // Fit for pictures and videos
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        visible: window.showsMedia
                        spacing: 8

                        SectionTitle {
                            Layout.topMargin: 0
                            text: "Fit to screen"
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            ChoiceButton {
                                text: "Fill"
                                checked: window.fillMode === Image.PreserveAspectCrop
                                onClicked: window.fillMode = Image.PreserveAspectCrop
                            }
                            ChoiceButton {
                                text: "Fit"
                                checked: window.fillMode === Image.PreserveAspectFit
                                onClicked: window.fillMode = Image.PreserveAspectFit
                            }
                            ChoiceButton {
                                text: "Stretch"
                                checked: window.fillMode === Image.Stretch
                                onClicked: window.fillMode = Image.Stretch
                            }
                        }
                        Hint {
                            text: window.fillMode === Image.PreserveAspectCrop ? "Covers the whole screen; edges may be trimmed."
                                : window.fillMode === Image.PreserveAspectFit ? "Shows everything; you may see bars at the sides."
                                : "Fills the screen exactly; may look squashed."
                        }
                    }
                }
            }
        }

        // Settings sidebar
        Rectangle {
            Layout.preferredWidth: 420
            Layout.fillHeight: true
            radius: 16
            color: window.cardColor

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                ScrollView {
                    id: scroller
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentWidth: availableWidth
                    clip: true
                    // Always show the scrollbar when there's more below, so nobody misses the settings.
                    ScrollBar.vertical.policy: contentHeight > height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff

                    ColumnLayout {
                        x: 22
                        width: scroller.availableWidth - 44
                        spacing: 10

                        Item { Layout.preferredHeight: 12 }

                        Label {
                            Layout.fillWidth: true
                            text: "Choose your wallpaper"
                            font.pixelSize: 20
                            font.weight: Font.DemiBold
                        }
                        Hint {
                            text: "Click one to preview it."
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            columns: 2
                            columnSpacing: 12
                            rowSpacing: 14

                            Repeater {
                                model: window.gallery
                                delegate: GalleryTile {}
                            }

                            // Bring your own picture or video
                            AbstractButton {
                                id: ownTile
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                implicitHeight: width * 9 / 16 + 42
                                hoverEnabled: true
                                enabled: !window.busy
                                onClicked: mediaDialog.open()

                                contentItem: Item {
                                    Rectangle {
                                        id: ownThumb
                                        width: parent.width
                                        height: width * 9 / 16
                                        radius: 10
                                        color: ownTile.hovered ? window.raisedColor : "transparent"
                                        border.width: 1
                                        border.color: ownTile.hovered ? window.accentColor : "#4a4f63"
                                        Label {
                                            anchors.centerIn: parent
                                            text: "+"
                                            font.pixelSize: 34
                                            font.weight: Font.Light
                                            color: ownTile.hovered ? window.accentColor : window.mutedText
                                        }
                                    }
                                    ColumnLayout {
                                        anchors.top: ownThumb.bottom
                                        anchors.topMargin: 6
                                        width: parent.width
                                        spacing: 0
                                        Label {
                                            Layout.fillWidth: true
                                            text: "Your own"
                                            font.weight: Font.Medium
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            text: "picture or video"
                                            font.pixelSize: 12
                                            color: window.mutedText
                                        }
                                    }
                                }
                            }
                        }

                        // ---- Background app behaviour (Windows)
                        SectionTitle {
                            visible: applier.desktopHost
                            text: "While BgEngine is running"
                        }
                        SettingSwitch {
                            visible: applier.autostartSupported
                            text: "Start when I sign in"
                            hint: "Your live wallpaper comes back after a restart."
                            checked: applier.startOnLogin
                            onToggled: checked => applier.startOnLogin = checked
                        }
                        SettingSwitch {
                            visible: applier.desktopHost
                            text: "Pause during games and fullscreen apps"
                            hint: "Saves power when you can't see the desktop anyway."
                            checked: applier.pauseOnFullscreen
                            onToggled: checked => applier.pauseOnFullscreen = checked
                        }
                        SettingSwitch {
                            visible: applier.desktopHost
                            text: "Pause when on battery"
                            hint: "Helps your laptop battery last longer."
                            checked: applier.pauseOnBattery
                            onToggled: checked => applier.pauseOnBattery = checked
                        }
                        Hint {
                            visible: applier.desktopHost
                            text: "These take effect right away."
                        }

                        // ---- Advanced
                        ItemDelegate {
                            Layout.fillWidth: true
                            Layout.topMargin: 14
                            leftPadding: 0
                            text: (window.advancedOpen ? "▾  " : "▸  ") + "Advanced settings"
                            font.pixelSize: 13
                            onClicked: window.advancedOpen = !window.advancedOpen
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: window.advancedOpen
                            spacing: 10

                            Hint {
                                text: "For shader authors. You don't need any of this to use BgEngine."
                            }

                            Button {
                                Layout.fillWidth: true
                                text: "Open a shader file..."
                                enabled: !window.busy
                                onClicked: shaderDialog.open()
                            }
                            Hint {
                                text: "GLSL and Shadertoy .frag/.vert files are converted automatically. Compiled .qsb files work too."
                            }

                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2
                                columnSpacing: 12
                                rowSpacing: 6

                                Label {
                                    text: "Show"
                                }
                                ComboBox {
                                    id: sourceModeBox
                                    Layout.fillWidth: true
                                    textRole: "label"
                                    valueRole: "value"
                                    model: [
                                        { label: "Shader", value: "shader" },
                                        { label: "Picture", value: "image" },
                                        { label: "Video", value: "video" },
                                        { label: "Shader over picture/video", value: "composite" }
                                    ]
                                    // indexOfValue() needs the model, so bind once it exists
                                    Component.onCompleted: currentIndex = Qt.binding(() => indexOfValue(window.sourceMode))
                                    onActivated: {
                                        window.sourceMode = currentValue
                                        currentIndex = Qt.binding(() => indexOfValue(window.sourceMode))
                                    }
                                }

                                Label {
                                    text: "Shader type"
                                }
                                ComboBox {
                                    id: shaderModeBox
                                    Layout.fillWidth: true
                                    textRole: "label"
                                    valueRole: "value"
                                    model: [
                                        { label: "Shadertoy", value: "shadertoy" },
                                        { label: "Vertex + fragment", value: "standard" }
                                    ]
                                    // indexOfValue() needs the model, so bind once it exists
                                    Component.onCompleted: currentIndex = Qt.binding(() => indexOfValue(window.shaderMode))
                                    onActivated: {
                                        window.shaderMode = currentValue
                                        currentIndex = Qt.binding(() => indexOfValue(window.shaderMode))
                                    }
                                }

                                Label {
                                    text: "Frame rate"
                                }
                                SpinBox {
                                    Layout.fillWidth: true
                                    from: 1
                                    to: 240
                                    editable: true
                                    value: window.fpsCap
                                    onValueModified: window.fpsCap = value
                                }
                            }

                            CheckBox {
                                text: "Post-processing shader"
                                checked: window.postProcessEnabled
                                onToggled: window.postProcessEnabled = checked
                            }
                            CheckBox {
                                // The desktop icons sit on top of the wallpaper on Windows, so it never sees the mouse.
                                visible: !applier.desktopHost
                                text: "Let shaders react to the mouse"
                                checked: window.mouseUniforms
                                onToggled: window.mouseUniforms = checked
                            }
                        }

                        Item { Layout.preferredHeight: 16 }
                    }
                }

                // Footer: status + the one button that matters
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: "#2c2f3d"
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: 20
                    spacing: 10

                    Rectangle {
                        Layout.fillWidth: true
                        visible: window.statusText.length > 0
                        radius: 10
                        color: window.statusKind === "error" ? "#3b1f27"
                             : window.statusKind === "ok" ? "#1b3427" : window.raisedColor
                        implicitHeight: statusColumn.implicitHeight + 20

                        ColumnLayout {
                            id: statusColumn
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10
                                Label {
                                    Layout.alignment: Qt.AlignTop
                                    text: window.statusKind === "error" ? "!" : "✓"
                                    font.bold: true
                                    color: window.statusKind === "error" ? "#ff8a9a" : "#7ddc9a"
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: window.statusText
                                    wrapMode: Text.WordWrap
                                }
                            }
                            Label {
                                visible: window.statusDetails.length > 0
                                text: window.detailsOpen ? "Hide details" : "Show details"
                                font.pixelSize: 12
                                font.underline: true
                                color: window.mutedText
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: window.detailsOpen = !window.detailsOpen
                                }
                            }
                            TextArea {
                                Layout.fillWidth: true
                                visible: window.detailsOpen
                                readOnly: true
                                selectByMouse: true
                                wrapMode: TextEdit.Wrap
                                text: window.statusDetails
                                font.family: Qt.platform.os === "windows" ? "Consolas" : "monospace"
                                font.pixelSize: 11
                            }
                        }
                    }

                    Button {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 56
                        text: "Set as wallpaper"
                        highlighted: true
                        enabled: !window.busy
                        font.pixelSize: 16
                        font.capitalization: Font.MixedCase
                        onClicked: window.applyWallpaper()
                    }

                    Button {
                        Layout.fillWidth: true
                        visible: applier.desktopHost
                        flat: true
                        text: "Turn off live wallpaper"
                        font.capitalization: Font.MixedCase
                        onClicked: {
                            applier.stopHost()
                            window.showApplierResult()
                            window.appliedKey = ""
                        }
                    }
                }
            }
        }
    }
}
