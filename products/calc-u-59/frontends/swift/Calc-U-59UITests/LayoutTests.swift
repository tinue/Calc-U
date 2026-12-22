import XCTest

/// The window without its ROMs, and the landscape layout of a wide window.
/// The portrait bar is FamilyStructureTests.test_iphone_portrait_reaches_every_control.
final class LayoutTests: XCTestCase {

    override func setUpWithError() throws {
        continueAfterFailure = false
    }

    /// Leave the simulator in portrait after all tests complete so the next run
    /// starts in the expected orientation without a rotation dance.
    override class func tearDown() {
        XCUIDevice.shared.orientation = .portrait
        super.tearDown()
    }

    // MARK: - ROM files missing

    /// A file of the full set missing (the DEBUG-only launch variable
    /// CALCU59_ROM_LEAVE_OUT leaves it out of the lookup): the window shows the
    /// lookup's text naming it, in place of the calculator.
    @MainActor
    func testRomMissingShowsMessage() throws {
        XCUIDevice.shared.orientation = .portrait
        let app = XCUIApplication()
        app.launchArguments += ["--settings-file", writeSettingsFile([])]
        app.launchEnvironment["CALCU59_ROM_LEAVE_OUT"] = "TMC0583.txt"
        app.launch()
        let text = app.staticTexts["romsMissingText"]
        XCTAssertTrue(text.waitForExistence(timeout: 10), "no ROMs-missing text")
        XCTAssertTrue(text.label.contains("TMC0583.txt: missing"), "the text does not name the file: \(text.label)")
        XCTAssertTrue(text.label.contains("The full set of ROM files is needed"))
        XCTAssertFalse(app.buttons["bar-more"].exists, "the calculator is shown")
        // No bar; Help still works.
        XCTAssertFalse(app.descendants(matching: .any)["bar-model"].exists, "a control bar without the ROMs")
        XCTAssertTrue(app.buttons["item-help"].exists, "no help without the ROMs")
    }

    // MARK: - Landscape

    /// Landscape: the card button's label is on one line, and a wide window
    /// shows the debugger beside the calculator whatever "Debug Page in Portrait" says — iPad, and iPhone Duo opened
    /// flat (the library's view rule on TIChrome: the room beside the
    /// faceplate takes the printer and the debugger, 256 + 220 pt, and the
    /// window is 560 pt high). Plain iPhones stay in portrait, so the test
    /// skips there.
    @MainActor
    func testWideWindowShowsDebugger() throws {
        let app = launchApp(orientation: .landscapeLeft)
        XCTAssertTrue(app.buttons["bar-more"].waitForExistence(timeout: 5))
        // The window frame includes the safe-area insets the app's layout excludes;
        // close enough on the devices this runs on (iPad, iPhone Duo).
        let frame = app.windows.firstMatch.frame
        let (w, h) = (max(frame.width, frame.height), min(frame.width, frame.height))
        // Page arrows mean the paged (portrait) layout: the device didn't rotate.
        guard !app.buttons["btn-page-right"].exists else {
            throw XCTSkip("App stays in portrait on this device")
        }
        assertSingleLineLabel(app.buttons["bar-media-card-reader"])
        attachScreenshot(app, name: "Landscape — \(deviceDescription)")
        let faceplate = (h - 66) * 2064 / 4075   // the column's bar and insets above and below
        let wide = h >= 560 && w - 18 - faceplate >= 256 + 220
        XCTAssertEqual(app.buttons["btn-tab-calculator"].waitForExistence(timeout: 3), wide,
                       "Debugger visibility wrong for a \(w) × \(h) pt window")
        guard wide else { return }
        // The tabs must take taps: on the open iPhone Duo they once sat in the
        // window's top band, which swallowed them (Shared mobileTopMargin).
        app.buttons["btn-tab-cpu"].tap()
        XCTAssertTrue(app.buttons["btn-cpu-step"].waitForExistence(timeout: 2), "CPU tab didn't open")
        app.buttons["btn-tab-calculator"].tap()
        XCTAssertTrue(app.buttons["btn-freeze"].waitForExistence(timeout: 2), "CALCULATOR tab didn't open")
    }

    // MARK: - Helpers

    private var deviceDescription: String {
        let device = UIDevice.current
        return "\(device.model) \(device.systemVersion)"
    }
}
