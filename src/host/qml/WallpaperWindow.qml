import QtQuick
import BgEngine
import BgEngineHost

// One of these per monitor. bgengine-host parents it into the desktop layer.
Window {
    id: root

    required property HostConfig config
    property bool paused: false

    visible: false
    color: "black"

    BgEngineView {
        anchors.fill: parent
        sourceMode: root.config.sourceMode
        shaderMode: root.config.shaderMode
        imageSource: root.config.imageSource
        videoSource: root.config.videoSource
        vertexShader: root.config.vertexShader
        fragmentShader: root.config.fragmentShader
        postProcessShader: root.config.postProcessShader
        fpsCap: root.config.fpsCap
        postProcessEnabled: root.config.postProcessEnabled
        mouseUniforms: root.config.mouseUniforms
        effectOpacity: root.config.effectOpacity
        fillMode: root.config.fillMode
        paused: root.paused
    }
}
