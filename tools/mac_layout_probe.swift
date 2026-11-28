// Types key sequences through an installed macOS keyboard layout, using the
// layout's own data (UCKeyTranslate), and prints what each would produce.
// tools/gen_keymap_mac.py drives it; it is the macOS counterpart of a KLC file.
//
//   swift tools/mac_layout_probe.swift com.apple.keylayout.Swedish-Pro < seqs
//
// stdin: one sequence per line, "mods vk mods vk ..." in hex. mods are in
// UCKeyTranslate form (0x02 Shift, 0x08 Option); vk are kVK_* codes.
// stdout: per line, the UTF-16 code units produced, in hex, then " DEAD" if a
// dead key is still pending at the end.
// stderr, first line: "name<TAB>macOS version" for the generated header.
import Carbon
import Foundation

let wanted = CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : ""

let sources = TISCreateInputSourceList(nil, true)!.takeRetainedValue() as! [TISInputSource]
func string(_ s: TISInputSource, _ key: CFString) -> String? {
    guard let p = TISGetInputSourceProperty(s, key) else { return nil }
    return Unmanaged<CFString>.fromOpaque(p).takeUnretainedValue() as String
}
guard let src = sources.first(where: { string($0, kTISPropertyInputSourceID) == wanted }) else {
    let ids = sources.compactMap { string($0, kTISPropertyInputSourceID) }
        .filter { $0.hasPrefix("com.apple.keylayout.") }
    fputs("no installed layout \"\(wanted)\". Available:\n  \(ids.joined(separator: "\n  "))\n", stderr)
    exit(1)
}
guard let ptr = TISGetInputSourceProperty(src, kTISPropertyUnicodeKeyLayoutData) else {
    fputs("\(wanted) has no Unicode layout data\n", stderr)
    exit(1)
}
let data = Unmanaged<CFData>.fromOpaque(ptr).takeUnretainedValue() as Data
let name = string(src, kTISPropertyLocalizedName) ?? wanted
fputs("\(name)\t\(ProcessInfo.processInfo.operatingSystemVersionString)\n", stderr)

// The keyboard type selects among a layout's per-hardware key maps. The ISO
// table is what a European user's Mac uses; the two keys it disagrees with
// ANSI on (0x35, 0x64 in HID terms) are excluded by the generator anyway.
let isoKeyboardType: UInt32 = 43

while let line = readLine() {
    let toks = line.split(separator: " ").compactMap { UInt16($0, radix: 16) }
    var dead: UInt32 = 0
    var out = [UniChar]()
    data.withUnsafeBytes { raw in
        let layout = raw.bindMemory(to: UCKeyboardLayout.self).baseAddress!
        var i = 0
        while i + 1 < toks.count {
            var chars = [UniChar](repeating: 0, count: 8)
            var n = 0
            _ = UCKeyTranslate(layout, toks[i + 1], UInt16(kUCKeyActionDown), UInt32(toks[i]),
                               isoKeyboardType, 0, &dead, chars.count, &n, &chars)
            out += chars[0..<n]
            i += 2
        }
    }
    print(out.map { String(format: "%04X", $0) }.joined(separator: " ") + (dead != 0 ? " DEAD" : ""))
}
