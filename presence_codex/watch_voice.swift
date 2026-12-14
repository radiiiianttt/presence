import AppKit
import CoreAudio
import Foundation

let arguments = Array(CommandLine.arguments.dropFirst())
guard arguments.isEmpty || (arguments.count == 2 && arguments[0] == "--meter") else {
    FileHandle.standardError.write(Data("Usage: watch_voice [--meter <voice meter executable>]\n".utf8))
    exit(2)
}

let runtime = FileManager.default.temporaryDirectory.appendingPathComponent("presence-codex")
try FileManager.default.createDirectory(at: runtime, withIntermediateDirectories: true,
                                        attributes: [.posixPermissions: 0o700])
let lock = open(runtime.appendingPathComponent("voice.lock").path, O_CREAT | O_RDWR | O_CLOEXEC, 0o600)
guard lock >= 0 else {
    print("Could not open the Presence voice watcher lock.")
    exit(1)
}
guard flock(lock, LOCK_EX | LOCK_NB) == 0 else {
    print("The Presence voice watcher is already running.")
    exit(1)
}

@MainActor
final class VoiceWatcher {
    private let bundleID = "com.openai.codex"
    private let stopGraceSeconds: TimeInterval = 0.6
    private let handler = URL(fileURLWithPath: #filePath)
        .deletingLastPathComponent()
        .appendingPathComponent("presence_hook.py")
    private let meterPath: String?
    private var voiceStream: (process: Process, input: FileHandle)?
    private var recording: Bool?
    private var lastInputAt: TimeInterval?

    init(meterPath: String?) {
        self.meterPath = meterPath
    }

    private func updateVoiceStream(_ active: Bool) {
        if !active {
            // EOF stops the meter, including when this watcher exits.
            try? voiceStream?.input.close()
            voiceStream = nil
        } else if let meterPath {
            let stream = Process()
            let gate = Pipe()
            stream.executableURL = URL(fileURLWithPath: "/usr/bin/python3")
            let bridge = handler.deletingLastPathComponent().appendingPathComponent("voice_stream.py")
            stream.arguments = ["-B", bridge.path, meterPath]
            stream.standardInput = gate
            do {
                try stream.run()
                voiceStream = (stream, gate.fileHandleForWriting)
            } catch {
                FileHandle.standardError.write(Data("Could not start Presence voice meter.\n".utf8))
            }
        }
    }

    private func reportRecording(_ active: Bool) -> Bool {
        let command = Process()
        command.executableURL = URL(fileURLWithPath: "/usr/bin/python3")
        command.arguments = ["-B", handler.path, "--recording", active ? "start" : "stop"]
        do {
            try command.run()
            command.waitUntilExit()
            return command.terminationStatus == 0
        } catch {
            return false
        }
    }

    func finish() {
        updateVoiceStream(false)
        _ = reportRecording(false)
        exit(0)
    }

    func poll() {
        let apps = NSRunningApplication.runningApplications(withBundleIdentifier: bundleID)
        if apps.isEmpty { finish() }
        guard let processes = try? AudioHardwareSystem.shared.processes else { return }

        let appPIDs = Set(apps.map(\.processIdentifier))
        let inputActive = processes.contains { process in
            guard (try? process.isRunningInput) == true, let pid = try? process.pid else { return false }
            let audioBundle = (try? process.bundleID) ?? ""
            return appPIDs.contains(pid) || audioBundle == bundleID || audioBundle == bundleID + ".helper"
        }
        let foreground = NSWorkspace.shared.frontmostApplication?.bundleIdentifier == bundleID
        let now = ProcessInfo.processInfo.systemUptime
        if inputActive && (foreground || recording == true) {
            lastInputAt = now
        }
        // Core Audio can briefly drop the input stream during one recording.
        let active = lastInputAt.map { now - $0 < stopGraceSeconds } ?? false
        if recording != active {
            if !active { updateVoiceStream(false) }
            if reportRecording(active) {
                recording = active
                if active { updateVoiceStream(true) }
            }
        }
    }
}

let watcher = VoiceWatcher(meterPath: arguments.last)
let signals = [SIGINT, SIGTERM].map { number in
    signal(number, SIG_IGN)
    let handler = DispatchSource.makeSignalSource(signal: number, queue: .main)
    handler.setEventHandler { MainActor.assumeIsolated { watcher.finish() } }
    handler.resume()
    return handler
}
FileHandle.standardOutput.write(Data("Watching Codex microphone activity. Control-C to stop.\n".utf8))
watcher.poll()
Timer.scheduledTimer(withTimeInterval: 0.2, repeats: true) { _ in
    MainActor.assumeIsolated { watcher.poll() }
}
withExtendedLifetime(signals) {
    RunLoop.main.run()
}
