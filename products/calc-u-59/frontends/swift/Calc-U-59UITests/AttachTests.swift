import XCTest

/// Harness attach in the simulator: the app's
/// Debug build opens its session on 127.0.0.1:<port>; the test, which runs in
/// the same simulator, attaches as `calcu attach` would. Part of
/// UIRegressionTests. A fixed port of its own, so it does not meet an app
/// started by hand on 59059 (a parallel run on two simulators needs two).
final class AttachTests: XCTestCase {
    static let port: UInt16 = 59160

    override func setUp() {
        continueAfterFailure = false
    }

    private func launchAttached() -> (XCUIApplication, HarnessClient) {
        let app = XCUIApplication()
        app.launchArguments += ["--settings-file", writeSettingsFile([]), "--attach-port", String(Self.port)]
        app.launch()
        let harness = HarnessClient()
        XCTAssertTrue(harness.connect(port: Self.port), "no harness attach on 127.0.0.1:\(Self.port)")
        return (app, harness)
    }

    /// The emulated seconds `ticks` reports.
    private func seconds(_ harness: HarnessClient) -> Double {
        let r = harness.command("ticks")
        XCTAssertEqual(r.first, "done 2", "ticks: \(r)")
        guard r.count == 3, r[2].hasPrefix("seconds: ") else { return 0 }
        return Double(r[2].dropFirst("seconds: ".count)) ?? 0
    }

    /// Reads what came on the connection for a second (the messages go on
    /// coming; a reply left from the time the app was away is read with them).
    private func drain(_ harness: HarnessClient) {
        let end = Date().addingTimeInterval(1)
        while Date() < end, harness.line(timeout: end.timeIntervalSinceNow) != nil {}
    }

    /// Home sends suspend and the session thread stops calling; back in
    /// front it calls again. iOS may stop the process once the suspend is
    /// carried out (its background task ends then); a reply that comes while
    /// the app is away is a refusal ("the app is suspended").
    func testBackgroundSuspendsAndContinues() throws {
        let (app, harness) = launchAttached()
        XCTAssertEqual(harness.command("wait 1s", timeout: 15).first, "done 2")
        let before = seconds(harness)
        let w0 = Date()

        XCUIDevice.shared.press(.home)
        // Until the scene has gone to the background a command is still done.
        var away: String?
        let until = Date().addingTimeInterval(5)
        while Date() < until {
            away = harness.command("ticks", timeout: 2).first
            if away != "done 2" { break }
            Thread.sleep(forTimeInterval: 0.1)
        }
        let note = "a command while in the background: \(away ?? "no reply (the process is stopped)")"
        add(XCTAttachment(string: note))
        print("[background] \(note)")
        if let away { XCTAssertEqual(away, "refused: the app is suspended") }
        Thread.sleep(forTimeInterval: 3)

        app.activate()
        XCTAssertTrue(app.wait(for: .runningForeground, timeout: 10))
        drain(harness)
        let after = seconds(harness)
        let wall = Date().timeIntervalSince(w0)
        print(String(format: "[background] away %.2f s of wall time, %.2f s of emulated time", wall, after - before))
        XCTAssertLessThan(after - before, wall - 2, "the session ran while the app was in the background")
        // Calls again: emulated time passes on the app's clock.
        let t0 = Date()
        XCTAssertEqual(harness.command("wait 500ms", timeout: 10).first, "done 2")
        XCTAssertLessThan(Date().timeIntervalSince(t0), 2)
        harness.send("quit")
        app.terminate()
    }
}
