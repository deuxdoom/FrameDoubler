import QtQuick
import QtTest
import FrameDoubler

Item {
    width: 400; height: 200
    QtObject {
        id: framedoubler
        property bool hasSource: true
        property int previewRotation: 0
        function rotatePictureClockwise() { previewRotation = (previewRotation + 90) % 360 }
    }
    RotateButton { id: pro; x: 50; y: 60 }
    RotateButton { id: cine; x: 150; y: 60 }
    TestCase {
        name: "PictureRotation"
        when: windowShown
        function init() { framedoubler.hasSource = true; framedoubler.previewRotation = 0 }
        function test_sharedAndWrap() {
            for (let n = 1; n <= 12; ++n) {
                const button = n % 2 ? pro : cine
                mouseClick(button, button.width / 2, button.height / 2)
                compare(framedoubler.previewRotation, (n % 4) * 90)
                verify(pro.tip.indexOf(String(framedoubler.previewRotation) + "°") >= 0)
                compare(pro.tip, cine.tip)
            }
        }
        function test_noSource() {
            framedoubler.hasSource = false
            mouseClick(pro, 14, 14)
            mouseClick(cine, 14, 14)
            compare(framedoubler.previewRotation, 0)
            compare(pro.enabled, false)
        }
    }
}
