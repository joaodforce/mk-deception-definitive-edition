// The pictures for the game's shortcuts on the Apple TV's home screen (Top Shelf): swift pictures.swift [folder for them]
// The game draws them itself, from your own discs, without a window or sound. They are parts of the game: never commit them.
// It needs ./scorpion, the game for the Mac; apple-tv/build.sh makes that and runs this.
import CoreImage
import Foundation

struct Shot {
    let name: String, tick: Int, options: [String]
    let part: (x: Double, y: Double, width: Double)     // of the picture, 0 to 1 from the top left; its height follows, as all are 16:9
    var stops = 0.0                                     // brighter by so many: some places are dark on a home screen
}
let shots = [
    Shot(name: "arcade", tick: 546, options: ["--mode", "arcade", "--input", "250:3,254:-,330:3,334:-,410:3,414:-"], part: (0.33, 0.05, 0.60), stops: 0.7),
    Shot(name: "versus", tick: 420, options: ["--fight", "SCORPION", "SUB-ZERO", "--arena", "data/dragonmountain.ssf"], part: (0.17, 0.21, 0.66), stops: 0.5),
    Shot(name: "konquest", tick: 800, options: ["--screen", "12"], part: (0.01, 0.175, 0.64), stops: 0.4),
    Shot(name: "chess", tick: 900, options: ["--screen", "8"], part: (0.16, 0.10, 0.70), stops: 0.3),
    Shot(name: "puzzle", tick: 1680, options: ["--screen", "9", "--input", "any22"], part: (0.03, 0.05, 0.94), stops: 1.0),
    Shot(name: "krypt", tick: 420, options: ["--screen", "11"], part: (0.30, 0.22, 0.60), stops: 1.6),
]
/* any22 plays well with the files we had when we chose it. With other discs' files the same buttons lead elsewhere, even out of the game;
   then these make a plainer picture. */
let plainPuzzle = Shot(name: "puzzle", tick: 1680, options: ["--screen", "9", "--input",
    "250:3,254:-,400:3,404:-,600:3,604:-,900:l,903:-,906:d,936:-,946:r,949:-,952:d,982:-,992:l,995:-,998:l,1001:-,1004:d,1034:-,1044:d,1074:-,1084:r,1087:-,1090:r,1093:-,1096:d,1126:-,1136:l,1139:-,1142:d,1172:-,1182:r,1185:-,1188:r,1191:-,1194:r,1197:-,1200:d,1230:-,1240:l,1243:-,1246:l,1249:-,1252:d,1282:-,1292:l,1295:-,1298:d,1328:-,1338:r,1341:-,1344:d,1374:-,1384:l,1387:-,1390:l,1393:-,1396:d,1426:-,1436:d,1466:-,1476:r,1479:-,1482:r,1485:-,1488:d,1518:-,1528:l,1531:-,1534:d,1564:-,1574:r,1577:-,1580:r,1583:-,1586:r,1589:-,1592:d,1622:-,1632:l,1635:-,1638:l,1641:-,1644:d,1674:-"], part: (0.03, 0.05, 0.94), stops: 1.0)
let width = 1680.0, height = 945.0      // as large as the home screen shows them on a 4K television

let here = URL(fileURLWithPath: #filePath).standardizedFileURL.absoluteURL.deletingLastPathComponent(), root = ProcessInfo.processInfo.environment["MKD_ROOT"].map { URL(fileURLWithPath: $0) } ?? here.deletingLastPathComponent().deletingLastPathComponent()      // the builder says where
let to = CommandLine.arguments.count > 1 ? URL(fileURLWithPath: CommandLine.arguments[1]) : here.appendingPathComponent("pictures")
let work = FileManager.default.temporaryDirectory.appendingPathComponent("mkd-shelf-\(ProcessInfo.processInfo.processIdentifier)")
try FileManager.default.createDirectory(at: work, withIntermediateDirectories: true)
try FileManager.default.createDirectory(at: to, withIntermediateDirectories: true)
defer { try? FileManager.default.removeItem(at: work) }

func draw(_ s: Shot) throws -> Process {
    let p = Process()
    p.executableURL = ProcessInfo.processInfo.environment["MKD_GAME"].map { URL(fileURLWithPath: $0) } ?? root.appendingPathComponent("scorpion"); p.currentDirectoryURL = root
    p.arguments = s.options + ["--size", "3840x2160", "--run", "\(s.tick)", "--draw-from", "\(s.tick - 30)", "--shot", work.appendingPathComponent(s.name + ".png").path]
    p.environment = ["SDL_AUDIODRIVER": "dummy", "PATH": "/usr/bin:/bin"]
    p.standardOutput = FileHandle.nullDevice; p.standardError = FileHandle.nullDevice
    try p.run(); return p
}
for pair in stride(from: 0, to: shots.count, by: 3).map({ shots[$0..<min($0 + 3, shots.count)] }) {
    let running = try pair.map(draw); running.forEach { $0.waitUntilExit() }
}
if !FileManager.default.fileExists(atPath: work.appendingPathComponent("puzzle.png").path) { try draw(plainPuzzle).waitUntilExit() }
let context = CIContext(), space = CGColorSpace(name: CGColorSpace.sRGB)!
for s in shots {
    guard var image = CIImage(contentsOf: work.appendingPathComponent(s.name + ".png")) else { print("no picture for \(s.name)"); exit(1) }
    let w = image.extent.width, h = image.extent.height, scale = width / (s.part.width * w)
    let box = CGRect(x: s.part.x * w, y: h - s.part.y * h - s.part.width * h, width: s.part.width * w, height: s.part.width * h)
    image = image.cropped(to: box).transformed(by: .init(translationX: -box.minX, y: -box.minY))
    image = image.clampedToExtent().applyingFilter("CILanczosScaleTransform", parameters: ["inputScale": scale]).applyingFilter("CIExposureAdjust", parameters: ["inputEV": s.stops])
    image = image.composited(over: CIImage.black).cropped(to: CGRect(x: 0, y: 0, width: width, height: height))
    try context.writeJPEGRepresentation(of: image, to: to.appendingPathComponent(s.name + ".jpg"), colorSpace: space, options: [kCGImageDestinationLossyCompressionQuality as CIImageRepresentationOption: 0.92])
}
print("made \(shots.count) pictures in \(to.path)")
