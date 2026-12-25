// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import MastKit
import SwiftUI

/// The pictures that were shown last, in the size that they are shown in: at most 12 MB, whatever the library has.
@MainActor
final class PictureStore {
    static let shared = PictureStore()
    static let room = 12 << 20
    private var images: [String: CGImage] = [:]
    /// The longest unused first.
    private var order: [String] = []
    private(set) var bytes = 0

    func image(_ key: String) -> CGImage? {
        guard let image = images[key] else { return nil }
        order.removeAll { $0 == key }
        order.append(key)
        return image
    }

    func keep(_ image: CGImage, _ key: String) {
        guard images[key] == nil else { return }
        images[key] = image
        order.append(key)
        bytes += image.bytesPerRow * image.height
        while bytes > Self.room, order.count > 1, let old = images.removeValue(forKey: order.removeFirst()) { bytes -= old.bytesPerRow * old.height }
    }

    func empty() { (images, order, bytes) = ([:], [], 0) }
}

/// A game's picture in a thin frame, or a frame with its first letter until that is there. It is read when it comes into view.
struct ArtView: View {
    @Environment(\.paint) private var paint
    @Environment(Model.self) private var model
    let game: Game
    let width: CGFloat
    let height: CGFloat
    @Held private var image: CGImage?
    @Environment(\.accessibilityReduceMotion) private var still

    private var side: Int { Int(max(width, height) * 2) }
    var body: some View {
        ZStack {
            paint.shade
            if let image {
                Image(decorative: image, scale: 2).resizable().aspectRatio(contentMode: .fill).frame(width: width, height: height).clipped().transition(.opacity)
            } else {
                Text(verbatim: String(game.name.prefix(1))).font(.system(size: height / 3, weight: .light)).foregroundStyle(paint.line)
            }
        }
        .frame(width: width, height: height)
        .framed(paint.line)
        .neverMirrored()
        .accessibilityHidden(true)
        .task(id: "\(model.pictureChanges) \(model.settings.loadPictures) \(model.steams.count)") {
            let key = "\(game.app) \(side)"
            if let kept = PictureStore.shared.image(key) { image = kept; return }
            let pictures = model.pictures, app = game.app, side = side
            var url = (try? await Command.aside { pictures.local(app) }) ?? nil
            if url == nil, !Task.isCancelled { url = await pictures.load(app) }
            guard let url, !Task.isCancelled, let read = (try? await Command.aside { Pictures.image(url, side: side) }) ?? nil else { if !Task.isCancelled { image = nil }; return }
            PictureStore.shared.keep(read, key)
            withAnimation(still ? nil : .easeOut(duration: 0.25)) { image = read }
        }
    }
}
