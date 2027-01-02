import XCTest

/// The shell's scenarios in the Swift frontend (UIRegressionTests). A row
/// that is "not there" is a test that finds no such element. The app is
/// launched with a settings file of its own and harness attach.
final class FamilyStructureTests: XCTestCase {

    override func setUpWithError() throws {
        continueAfterFailure = false
    }

    override class func tearDown() {
        XCUIDevice.shared.orientation = .portrait
        super.tearDown()
    }

    // MARK: - Helpers

    /// The app in its usual layout (iPhone portrait, iPad landscape), attached
    /// and idle.
    private func launch(settings: [String] = []) -> (XCUIApplication, HarnessClient) {
        let app = launchApp(orientation: UIDevice.current.userInterfaceIdiom == .pad ? .landscapeLeft : .portrait,
                            settings: settings)
        let harness = attachHarness()
        waitIdle(harness)
        return (app, harness)
    }

    private func element(_ app: XCUIApplication, _ id: String) -> XCUIElement {
        app.descendants(matching: .any)[id].firstMatch
    }

    /// An ASM overlay file without a HEX: line, which the session refuses with a notice naming it.
    private func badOverlay(_ name: String) throws -> String {
        let file = (NSTemporaryDirectory() as NSString).appendingPathComponent(name)
        try "Calc-U-59 ASM 2.0\n".write(toFile: file, atomically: true, encoding: .utf8)
        return file
    }

    private func lcd(_ harness: HarnessClient) -> String {
        let r = harness.command("display-text")
        return r.count > 1 ? r[1] : ""
    }

    // MARK: - The bar

    /// On an iPhone in portrait every control of the bar can be reached, and
    /// the card button's label is on one line.
    func test_iphone_portrait_reaches_every_control() throws {
        let app = launchApp(orientation: .portrait)
        for id in ["bar-model", "bar-slot-slot-1", "bar-media-card-reader", "bar-more"] {
            let e = element(app, id)
            XCTAssertTrue(e.waitForExistence(timeout: 5), "no \(id)")
            XCTAssertTrue(e.isHittable, "\(id) cannot be reached")
        }
        assertSingleLineLabel(element(app, "bar-media-card-reader"))
        attachScreenshot(app, name: "The bar in portrait")
        // The PC-100C on the paper page, beside the page arrow.
        app.buttons["btn-page-right"].tap()
        let plug = element(app, "bar-place-printer")
        XCTAssertTrue(plug.waitForExistence(timeout: 5), "no bar-place-printer on the paper page")
        XCTAssertTrue(plug.isHittable, "bar-place-printer cannot be reached")
        app.terminate()
    }

    // MARK: - The settings

    func test_the_settings() throws {
        let (app, harness) = launch()
        chooseFromMore(app, "settings")
        XCTAssertTrue(element(app, "settings-dialog").waitForExistence(timeout: 5), "no settings")
        var rows = ["setting-startup-model", "setting-preset-TI-59", "setting-preset-TI-58", "setting-preset-TI-58C",
                    "setting-display-led-style", "setting-trace-location", "setting-trace-max-file-size-mb"]
        rows += ["setting-keyboard-feedback", "setting-window-portrait-debug-page"]
        for id in rows {
            // The form is a list: a row further down is there once scrolled to.
            var found = element(app, id).waitForExistence(timeout: 2)
            for _ in 0..<4 where !found {
                element(app, "settings-dialog").swipeUp()
                found = element(app, id).waitForExistence(timeout: 1)
            }
            XCTAssertTrue(found, "no row \(id)")
        }
        element(app, "settings-dialog").swipeDown()
        XCTAssertFalse(app.staticTexts["Solid State Module"].exists, "a module row in the settings (the module is chosen on the bar)")
        // A change is applied and written at once.
        let toggle = element(app, "setting-window-portrait-debug-page")
        toggle.switches.firstMatch.exists ? toggle.switches.firstMatch.tap() : toggle.tap()
        let deadline = Date().addingTimeInterval(5)
        var state = ""
        while Date() < deadline {
            state = harness.command("state settings").joined(separator: "\n")
            if state.contains("\"portrait-debug-page\"") && state.contains("\"true\"") { break }
            Thread.sleep(forTimeInterval: 0.2)
        }
        XCTAssertTrue(state.contains("\"true\""), "the change was not written: \(state)")
        attachScreenshot(app, name: "The settings sheet")
        app.buttons["settings-close"].tap()
        XCTAssertTrue(element(app, "settings-dialog").waitForNonExistence(timeout: 5), "Done did not close it")
        app.terminate()
    }

    /// A notice that comes while the settings sheet is open shows over it.
    func test_notice_over_the_settings_sheet() throws {
        let (app, harness) = launch()
        chooseFromMore(app, "settings")
        XCTAssertTrue(element(app, "settings-dialog").waitForExistence(timeout: 5))
        _ = harness.command("c59 asm load \(try badOverlay("notes.asm"))")
        let ok = app.alerts.buttons["OK"].firstMatch   // the alert's OK (iOS drops the identifier `notice-ok` there)
        XCTAssertTrue(ok.waitForExistence(timeout: 5), "no notice over the sheet")
        ok.tap()
        XCTAssertTrue(element(app, "settings-dialog").exists, "the sheet went with the notice")
        app.terminate()
    }

    // MARK: - Examples, the printer

    func test_an_example() throws {
        let (app, harness) = launch()
        chooseFromMore(app, "examples")
        let group = app.buttons["Programs"]
        XCTAssertTrue(group.waitForExistence(timeout: 3), "no Programs group")
        group.tap()
        let sum = app.buttons["Sum of N numbers"]
        XCTAssertTrue(sum.waitForExistence(timeout: 3), "no Sum of N numbers")
        sum.tap()
        waitForOperation(harness, timeout: 60)
        // Its cue card above the keys, in its template.
        let card = element(app, "cue-card")
        XCTAssertTrue(card.waitForExistence(timeout: 5))
        XCTAssertEqual(card.label, "Sum 1..N")
        XCTAssertEqual(card.value as? String, "CueCard")
        // The display shows its result: 5 A is 15.
        XCTAssertEqual(harness.command("key 5 A", timeout: 20).first, "done")
        XCTAssertEqual(harness.command("wait 3s", timeout: 10).first, "done 2")
        XCTAssertTrue(lcd(harness).contains("15"), "5 A: \(lcd(harness))")
        attachScreenshot(app, name: "Example — Sum of N numbers")
        app.terminate()
    }

    /// A tap on the card area offers the module's programs; not on a card of one's own.
    func test_a_program_from_the_card_area() throws {
        let (app, harness) = launch()
        let area = element(app, "card-programs")
        XCTAssertTrue(area.waitForExistence(timeout: 5), "the card area offers nothing")
        area.tap()
        let program = element(app, "popup-item-program-2")
        XCTAssertTrue(program.waitForExistence(timeout: 3), "no program 2")
        attachScreenshot(app, name: "The programs at the card area")
        program.tap()
        let card = element(app, "cue-card")
        let module = XCTNSPredicateExpectation(predicate: NSPredicate(format: "value == 'SolidStateCard'"), object: card)
        XCTAssertEqual(XCTWaiter.wait(for: [module], timeout: 5), .completed, "no module card: \(String(describing: card.value))")
        XCTAssertTrue(area.exists)
        chooseFromMore(app, "module-menu")
        let programs = app.buttons["Program"]   // what is in a submenu has no identifier
        XCTAssertTrue(programs.waitForExistence(timeout: 3), "no Program in More")
        programs.tap()
        let third = app.buttons.matching(NSPredicate(format: "label BEGINSWITH '03'")).firstMatch
        XCTAssertTrue(third.waitForExistence(timeout: 3), "More has no programs")
        attachScreenshot(app, name: "The programs in More")
        third.tap()
        let next = XCTNSPredicateExpectation(predicate: NSPredicate(format: "label BEGINSWITH 'MATRIX ADDITION'"), object: card)
        XCTAssertEqual(XCTWaiter.wait(for: [next], timeout: 5), .completed, "program 3 was not selected: \(card.label)")
        app.terminate()
    }

    func test_the_printer() throws {
        let (app, harness) = launch()
        let right = app.buttons["btn-page-right"]
        if right.exists { right.tap() }   // the paged layout: the paper page, with the PC-100C's button
        let owner = element(app, "paper-owner")
        let plug = element(app, "bar-place-printer")
        XCTAssertTrue(plug.waitForExistence(timeout: 5))
        XCTAssertEqual(plug.value as? String, "Off")
        plug.tap()
        waitForOperation(harness, timeout: 20)
        XCTAssertEqual(element(app, "bar-place-printer").value as? String, "On")
        // A cut empties the dot strip with several bands in view; the app
        // keeps running and prints on the new paper.
        for n in ["1", "2 2", "3 3 3", "4 4 4 4"] {
            XCTAssertEqual(harness.command("key \(n) 2nd Prt", timeout: 10).first, "done")
        }
        XCTAssertEqual(harness.command("wait 2s", timeout: 10).first, "done 2")
        element(app, "paper-cut").tap()
        XCTAssertEqual(harness.command("key CLR 1 2 3", timeout: 10).first, "done")
        XCTAssertEqual(app.state, .runningForeground, "the app ended after a cut in dot mode")
        XCTAssertEqual(harness.command("key 2nd Prt", timeout: 10).first, "done")
        XCTAssertEqual(harness.command("wait 2s", timeout: 10).first, "done 2")
        XCTAssertTrue(owner.waitForExistence(timeout: 5))
        XCTAssertEqual(owner.label, "PC-100C")
        element(app, "paper-view-mode").tap()   // the text view
        let text = element(app, "paper-text")
        XCTAssertTrue(text.waitForExistence(timeout: 3))
        XCTAssertTrue(text.label.contains("123"), "the text view: \(text.label)")
        XCTAssertFalse(text.label.contains("4444"), "the cut kept the paper: \(text.label)")
        attachScreenshot(app, name: "The printer — printed")
        element(app, "paper-cut").tap()
        let emptied = XCTNSPredicateExpectation(predicate: NSPredicate(format: "NOT (label CONTAINS '123')"), object: text)
        XCTAssertEqual(XCTWaiter.wait(for: [emptied], timeout: 5), .completed, "Cut did not empty the paper")
        app.terminate()
    }

    // MARK: - The layouts

    func test_one_picture_per_layout() throws {
        let (app, _) = launch(settings: ["window.portrait-debug-page=true"])
        attachScreenshot(app, name: "Layout — the window")
        let right = app.buttons["btn-page-right"]
        if right.exists {   // the paged layout: calculator, paper, debugger
            right.tap()
            XCTAssertTrue(element(app, "paper-owner").waitForExistence(timeout: 3))
            attachScreenshot(app, name: "Layout — the paper page")
            app.buttons["btn-page-right"].tap()
            XCTAssertTrue(app.buttons["btn-tab-calculator"].waitForExistence(timeout: 3), "no debug page")
            attachScreenshot(app, name: "Layout — the debug page")
        } else {
            XCTAssertTrue(app.buttons["btn-tab-calculator"].exists, "the wide layout has no debug panel")
        }
        app.terminate()
    }
}
