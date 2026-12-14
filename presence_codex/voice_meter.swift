import AVFoundation
import Foundation

struct VoiceFrame {
    let level: Double
    let pitch: Double?
}

private let lowestPitch = 70.0
private let highestPitch = 430.0

func measure(_ samples: [Float], sampleRate: Double) -> VoiceFrame {
    guard !samples.isEmpty else { return VoiceFrame(level: 0, pitch: nil) }
    let sampleCount = Double(samples.count)
    let mean = samples.reduce(0.0) { $0 + Double($1) } / sampleCount
    let power = samples.reduce(0.0) { sum, sample in
        let centered = Double(sample) - mean
        return sum + centered * centered
    } / sampleCount
    let decibels = 10 * log10(max(power, 1e-12))
    let level = min(100, max(0, (decibels + 50) * 100 / 34))
    let pitch = decibels > -46 ? estimatePitch(samples, sampleRate: sampleRate) : nil
    return VoiceFrame(level: level, pitch: pitch)
}

private func estimatePitch(_ samples: [Float], sampleRate: Double) -> Double? {
    let step = max(1, Int(sampleRate / 12_000))
    let rate = sampleRate / Double(step)
    var reduced = [Float]()
    reduced.reserveCapacity(samples.count / step)
    for start in stride(from: 0, through: samples.count - step, by: step) {
        var sum: Float = 0
        for index in start..<(start + step) { sum += samples[index] }
        reduced.append(sum / Float(step))
    }

    let shortestPeriod = max(2, Int(rate / highestPitch))
    let longestPeriod = Int(ceil(rate / lowestPitch))
    let window = min(Int(rate * 0.024), reduced.count - longestPeriod)
    guard window >= 64, shortestPeriod < longestPeriod else { return nil }

    // YIN's normalized difference makes the first strong period win over its multiples.
    var difference = [Float](repeating: 1, count: longestPeriod + 1)
    var cumulative: Float = 0
    for lag in 1...longestPeriod {
        var squaredError: Float = 0
        for index in 0..<window {
            let error = reduced[index] - reduced[index + lag]
            squaredError += error * error
        }
        cumulative += squaredError
        if cumulative > 0 { difference[lag] = squaredError * Float(lag) / cumulative }
    }

    guard var lag = (shortestPeriod...longestPeriod).first(where: { difference[$0] < 0.18 }) else {
        return nil
    }
    while lag < longestPeriod && difference[lag + 1] < difference[lag] { lag += 1 }

    var period = Double(lag)
    if lag < longestPeriod {
        let before = Double(difference[lag - 1])
        let center = Double(difference[lag])
        let after = Double(difference[lag + 1])
        let curvature = before - 2 * center + after
        if curvature > 0 {
            period += 0.5 * (before - after) / curvature
        }
    }
    return min(highestPitch, max(lowestPitch, rate / period))
}

private final class VoiceMeter: @unchecked Sendable {
    private let queue = DispatchQueue(label: "local.presence.voice-meter")
    private let available = DispatchSemaphore(value: 1)
    private var level = 0.0
    private var pitch: Double?
    private var lastSampleAt = 0.0

    func capture(_ buffer: AVAudioPCMBuffer) {
        guard let channel = buffer.floatChannelData?[0], buffer.frameLength > 0,
              available.wait(timeout: .now()) == .success else { return }
        let rate = buffer.format.sampleRate
        let count = min(Int(buffer.frameLength), Int(rate * 0.08))
        let first = channel.advanced(by: Int(buffer.frameLength) - count)
        let samples = Array(UnsafeBufferPointer(start: first, count: count))

        queue.async {
            defer { self.available.signal() }
            let now = ProcessInfo.processInfo.systemUptime
            guard now - self.lastSampleAt >= 0.04 else { return }
            self.lastSampleAt = now
            let frame = measure(samples, sampleRate: rate)
            let response = frame.level > self.level ? 0.65 : 0.25
            self.level += (frame.level - self.level) * response

            var pitchBin = 0
            if let hertz = frame.pitch {
                let logarithm = log(hertz / lowestPitch) / log(highestPitch / lowestPitch)
                let smoothedPitch = self.pitch.map { $0 + (logarithm - $0) * 0.4 } ?? logarithm
                self.pitch = smoothedPitch
                pitchBin = 1 + Int((99 * smoothedPitch).rounded())
            } else {
                self.pitch = nil
            }

            let line = "\(Int(self.level.rounded())) \(pitchBin)\n"
            FileHandle.standardOutput.write(Data(line.utf8))
        }
    }
}

@MainActor
private final class MicrophoneSession {
    private var engine: AVAudioEngine?
    private let meter = VoiceMeter()

    func start(attempt: Int = 0) {
        // Re-read the input format on each attempt as the audio route settles.
        let engine = AVAudioEngine()
        let input = engine.inputNode
        let format = input.outputFormat(forBus: 0)
        guard format.channelCount > 0, format.sampleRate > 0 else {
            fail("Presence could not find a microphone input.")
        }
        input.installTap(onBus: 0, bufferSize: 2048, format: format) { @Sendable [meter] buffer, _ in
            meter.capture(buffer)
        }
        do {
            try engine.start()
            self.engine = engine
        } catch {
            input.removeTap(onBus: 0)
            let failure = error as NSError
            if failure.domain == "com.apple.coreaudio.avfaudio",
               failure.code == Int(EAGAIN), attempt < 3 {
                DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) { [self] in
                    start(attempt: attempt + 1)
                }
                return
            }
            fail("Presence could not start the microphone: \(error)")
        }
    }
}

private func fail(_ message: String) -> Never {
    FileHandle.standardError.write(Data((message + "\n").utf8))
    exit(1)
}

private func testMeter(rate: Double) {
    func tone(_ hertz: Double, amplitude: Double) -> VoiceFrame {
        let samples = (0..<2_048).map { Float(amplitude * sin(2 * .pi * hertz * Double($0) / rate)) }
        return measure(samples, sampleRate: rate)
    }

    for hertz in [82.0, 110, 175, 220, 330, 415] {
        let estimate = tone(hertz, amplitude: 0.1).pitch ?? 0
        guard abs(estimate - hertz) < 3 else { fail("Pitch check failed for \(hertz): \(estimate)") }
    }
    let quiet = tone(220, amplitude: 0.015)
    let loud = tone(220, amplitude: 0.12)
    let silence = measure([Float](repeating: 0, count: 2_048), sampleRate: rate)
    guard loud.level > quiet.level, silence.level == 0, silence.pitch == nil else {
        fail("Level or silence check failed.")
    }
    print("Measured six pitches and verified quiet, loud, and silent input at \(rate) Hz.")
}

if CommandLine.arguments.dropFirst().first == "--self-test" {
    testMeter(rate: 24_000)
    testMeter(rate: 48_000)
    exit(0)
}

private let session = MicrophoneSession()
switch AVCaptureDevice.authorizationStatus(for: .audio) {
case .authorized:
    session.start()
case .notDetermined:
    AVCaptureDevice.requestAccess(for: .audio) { granted in
        DispatchQueue.main.async {
            guard granted else { fail("Presence microphone access was declined.") }
            session.start()
        }
    }
default:
    fail("Presence needs microphone access to measure loudness and pitch.")
}
RunLoop.main.run()
