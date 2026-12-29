import XCTest

/// The window without its ROMs.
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
}
