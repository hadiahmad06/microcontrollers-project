// [AI-GENERATED: Claude Code]
// bt_rfcomm.swift - read a paired HC-06 (or any Bluetooth SPP device) directly over RFCOMM and copy every byte to
// stdout, without the /dev/cu.* serial port (macOS sometimes never creates that port for an HC-06).
//
// Build: swiftc -O tools/bt_rfcomm.swift -o ~/bt_logs/bt_rfcomm   (tools/bt.sh does this by itself)
// Run:   bt_rfcomm 00-21-13-00-4f-0d      (address of an already paired device; see tools/bt.sh pair)
// Exits 2 on bad usage / unknown device, 3 if the channel cannot be opened, 4 when the link closes.
// The terminal app needs Bluetooth access (System Settings > Privacy & Security > Bluetooth), as for blueutil.
// Written from Apple's IOBluetooth API (IOBluetoothDevice, IOBluetoothRFCOMMChannel); no code borrowed.
import Foundation
import IOBluetooth

/// Serial Port Profile service class (Bluetooth assigned number 0x1101).
let kSPP: BluetoothSDPUUID16 = 0x1101

/// Writes everything the RFCOMM channel receives to stdout and exits when the channel closes.
final class Reader: NSObject, IOBluetoothRFCOMMChannelDelegate {
    /// Called for every received chunk: copy it to stdout unbuffered.
    func rfcommChannelData(_ rfcommChannel: IOBluetoothRFCOMMChannel!, data dataPointer: UnsafeMutableRawPointer!,
                           length dataLength: Int) {
        FileHandle.standardOutput.write(Data(bytes: dataPointer, count: dataLength))
    }

    /// Called when the link drops (board off, out of range): exit so the caller can see it.
    func rfcommChannelClosed(_ rfcommChannel: IOBluetoothRFCOMMChannel!) {
        FileHandle.standardError.write("bt_rfcomm: link closed\n".data(using: .utf8)!)
        exit(4)
    }
}

/// Print a message on stderr and exit with the given code.
func fail(_ msg: String, _ code: Int32) -> Never {
    FileHandle.standardError.write("bt_rfcomm: \(msg)\n".data(using: .utf8)!)
    exit(code)
}

guard CommandLine.arguments.count == 2 else { fail("usage: bt_rfcomm xx-xx-xx-xx-xx-xx", 2) }
guard let dev = IOBluetoothDevice(addressString: CommandLine.arguments[1]) else {
    fail("bad address \(CommandLine.arguments[1])", 2)
}

// Find the SPP RFCOMM channel from the device's service records; ask the device (SDP) if none are cached yet.
// HC-05/HC-06 modules use channel 1, which is the fallback.
var channelID: BluetoothRFCOMMChannelID = 1
let spp = IOBluetoothSDPUUID(uuid16: kSPP)
if dev.getServiceRecord(for: spp) == nil {
    _ = dev.performSDPQuery(nil)
    let until = Date().addingTimeInterval(6)
    while dev.getServiceRecord(for: spp) == nil && Date() < until {
        RunLoop.current.run(until: Date().addingTimeInterval(0.2))
    }
}
if let rec = dev.getServiceRecord(for: spp) {
    var ch: BluetoothRFCOMMChannelID = 0
    if rec.getRFCOMMChannelID(&ch) == kIOReturnSuccess { channelID = ch }
}

let reader = Reader()
var channel: IOBluetoothRFCOMMChannel? = nil
let rc = dev.openRFCOMMChannelSync(&channel, withChannelID: channelID, delegate: reader)
if rc != kIOReturnSuccess || channel == nil {
    fail(String(format: "cannot open RFCOMM channel %d (IOReturn 0x%08x): is the board on and in range, and is no "
                 + "other device connected to it?", Int(channelID), UInt32(bitPattern: rc)), 3)
}
FileHandle.standardError.write("bt_rfcomm: connected, channel \(channelID)\n".data(using: .utf8)!)
RunLoop.main.run()
// [END AI-GENERATED]
