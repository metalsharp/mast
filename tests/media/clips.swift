// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// clips OUT.mp4 h264|hevc: three seconds of 320 x 240 at 30 pictures a second, with a key frame every 15, and stereo AAC of
// 440 Hz on the left and 1000 Hz on the right. Above, the left half is red, then green, then blue, a second each, and the
// right half white. Below, the left half's gray is 8 times the picture's number in its second, and the right half black.
import AVFoundation

let out = URL(fileURLWithPath: CommandLine.arguments[1])
try? FileManager.default.removeItem(at: out)
let writer = try! AVAssetWriter(outputURL: out, fileType: .mp4)
let codec: AVVideoCodecType = CommandLine.arguments[2] == "hevc" ? .hevc : .h264
let video = AVAssetWriterInput(mediaType: .video, outputSettings: [
    AVVideoCodecKey: codec, AVVideoWidthKey: 320, AVVideoHeightKey: 240,
    AVVideoColorPropertiesKey: [AVVideoColorPrimariesKey: AVVideoColorPrimaries_ITU_R_709_2, AVVideoTransferFunctionKey: AVVideoTransferFunction_ITU_R_709_2, AVVideoYCbCrMatrixKey: AVVideoYCbCrMatrix_ITU_R_601_4],
    AVVideoCompressionPropertiesKey: [AVVideoAverageBitRateKey: 2_000_000, AVVideoMaxKeyFrameIntervalKey: 15]])
let sound = AVAssetWriterInput(mediaType: .audio, outputSettings: [AVFormatIDKey: kAudioFormatMPEG4AAC, AVSampleRateKey: 48000, AVNumberOfChannelsKey: 2, AVEncoderBitRateKey: 192000])
video.expectsMediaDataInRealTime = false
let pixels = AVAssetWriterInputPixelBufferAdaptor(assetWriterInput: video, sourcePixelBufferAttributes: [kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, kCVPixelBufferWidthKey as String: 320, kCVPixelBufferHeightKey as String: 240])
writer.add(video)
writer.add(sound)
guard writer.startWriting() else { fatalError("\(writer.error!)") }
writer.startSession(atSourceTime: .zero)

// BT.601 of video's range, which the test expects back.
func yuv(_ r: Double, _ g: Double, _ b: Double) -> (UInt8, UInt8, UInt8) {
    let y = 0.299 * r + 0.587 * g + 0.114 * b
    return (UInt8((16 + 219 * y / 255).rounded()), UInt8((128 + 224 * (b - y) / 1.772 / 255).rounded()), UInt8((128 + 224 * (r - y) / 1.402 / 255).rounded()))
}
func picture(_ n: Int) -> CVPixelBuffer {
    var made: CVPixelBuffer?
    CVPixelBufferPoolCreatePixelBuffer(nil, pixels.pixelBufferPool!, &made)
    let b = made!
    CVPixelBufferLockBaseAddress(b, [])
    let luma = CVPixelBufferGetBaseAddressOfPlane(b, 0)!.assumingMemoryBound(to: UInt8.self), lumaRow = CVPixelBufferGetBytesPerRowOfPlane(b, 0)
    let chroma = CVPixelBufferGetBaseAddressOfPlane(b, 1)!.assumingMemoryBound(to: UInt8.self), chromaRow = CVPixelBufferGetBytesPerRowOfPlane(b, 1)
    let second = n / 30, gray = Double(8 * (n % 30))
    let color = [yuv(255, 0, 0), yuv(0, 255, 0), yuv(0, 0, 255)][second]
    for y in 0..<240 { for x in 0..<320 {
        let c = y < 120 ? (x < 160 ? color : yuv(255, 255, 255)) : (x < 160 ? yuv(gray, gray, gray) : yuv(0, 0, 0))
        luma[y * lumaRow + x] = c.0
        if x % 2 == 0 && y % 2 == 0 { chroma[y / 2 * chromaRow + x] = c.1; chroma[y / 2 * chromaRow + x + 1] = c.2 }
    } }
    CVPixelBufferUnlockBaseAddress(b, [])
    return b
}
var format = AudioStreamBasicDescription(mSampleRate: 48000, mFormatID: kAudioFormatLinearPCM, mFormatFlags: kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked, mBytesPerPacket: 8, mFramesPerPacket: 1, mBytesPerFrame: 8, mChannelsPerFrame: 2, mBitsPerChannel: 32, mReserved: 0)
var description: CMAudioFormatDescription?
CMAudioFormatDescriptionCreate(allocator: nil, asbd: &format, layoutSize: 0, layout: nil, magicCookieSize: 0, magicCookie: nil, extensions: nil, formatDescriptionOut: &description)
func tone(_ at: Int, _ count: Int) -> CMSampleBuffer {
    var values = [Float](repeating: 0, count: count * 2)
    for i in 0..<count { let t = Double(at + i) / 48000; values[2 * i] = Float(0.25 * sin(2 * .pi * 440 * t)); values[2 * i + 1] = Float(0.25 * sin(2 * .pi * 1000 * t)) }
    var block: CMBlockBuffer?, sample: CMSampleBuffer?
    CMBlockBufferCreateWithMemoryBlock(allocator: nil, memoryBlock: nil, blockLength: count * 8, blockAllocator: nil, customBlockSource: nil, offsetToData: 0, dataLength: count * 8, flags: 0, blockBufferOut: &block)
    CMBlockBufferReplaceDataBytes(with: &values, blockBuffer: block!, offsetIntoDestination: 0, dataLength: count * 8)
    CMAudioSampleBufferCreateReadyWithPacketDescriptions(allocator: nil, dataBuffer: block!, formatDescription: description!, sampleCount: count, presentationTimeStamp: CMTime(value: CMTimeValue(at), timescale: 48000), packetDescriptions: nil, sampleBufferOut: &sample)
    return sample!
}
var n = 0, heard = 0
while n < 90 || heard < 144000 {
    var idle = true
    if n < 90 && video.isReadyForMoreMediaData { pixels.append(picture(n), withPresentationTime: CMTime(value: CMTimeValue(n), timescale: 30)); n += 1; idle = false; if n == 90 { video.markAsFinished() } }
    if heard < 144000 && sound.isReadyForMoreMediaData { sound.append(tone(heard, 4800)); heard += 4800; idle = false; if heard == 144000 { sound.markAsFinished() } }
    if idle { usleep(1000) }
}
writer.endSession(atSourceTime: CMTime(value: 3, timescale: 1))
let done = DispatchSemaphore(value: 0)
writer.finishWriting { done.signal() }
done.wait()
if writer.status != .completed { fatalError("\(writer.error!)") }
