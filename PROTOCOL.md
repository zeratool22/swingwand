# Protocol (version 1)

**English** | [한국어](PROTOCOL.ko.md)

UDP, little-endian. The PC driver first sends a PING to port 28461 on the phone, and the phone replies to the address the PING came from.
Because the PC sends first, Windows Firewall usually needs no new inbound rule.

Every packet starts with the same 8 bytes.

| Offset | Type | Content |
|---|---|---|
| 0 | u32 | `0x444E5753` ("SWND") |
| 4 | u8 | Version = 1 |
| 5 | u8 | Packet type |
| 6 | u8 | Hand: 0 left, 1 right (only in packets from the phone) |
| 7 | u8 | Button bits: 1 menu, 2 system, 4 grip (STATE only) |

In the last column, each number before a type is the byte offset.

| Packet type | Direction | Length | Other fields |
|---|---|---|---|
| 1 PING | PC → phone | 24 | 8 u32 sequence, 16 i64 PC time ns |
| 2 PONG | phone → PC | 40 | 8 u32 sequence, 16 i64 PC time echoed, 24 i64 phone receive time ns, 32 i64 phone send time ns |
| 3 STATE | phone → PC | 52 | 8 u32 sequence, 12 u16 number of forward resets, 14 u8 trigger 0–255, 15 u8 battery %, 16 i64 sensor time ns, 24 f32×4 orientation xyzw, 40 f32×3 angular velocity rad/s |
| 4 HAPTIC | PC → phone | 12 | 8 u16 duration ms, 10 u8 strength 1–255 |
| 5 BYE | phone → PC | 8 | The app is no longer on screen |

The orientation is a quaternion that rotates the phone's sensor axes into world coordinates with Z up. The angular velocity is in the phone's sensor axes.
