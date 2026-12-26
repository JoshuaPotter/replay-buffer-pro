---
title: "Save OBS Replay Clips over obs-websocket | Replay Buffer Pro"
description: "Send the SaveClip vendor request over obs-websocket to save an OBS replay clip of any length, from 1 second to 6 hours. Request, duration formats and errors."
headline: "Save clips over obs-websocket"
lead: "Any obs-websocket v5 client can ask Replay Buffer Pro to save a replay clip of any length from 1 second to 6 hours, with no OBS hotkeys."
schemaType: "TechArticle"
datePublished: "2026-12-25"
---

## Before you start {#before-you-start}

You need:

- Replay Buffer Pro 1.8.0 or later. The `duration` field needs 1.9.0 or later.
- The obs-websocket server turned on in OBS, under **Tools → WebSocket Server Settings**.
- The [replay buffer running](https://joshuapotter.github.io/replay-buffer-pro/usage/#before-you-start), with recording not paused.

## Send a SaveClip request {#save-clip}

Send a `CallVendorRequest` with vendor `replay-buffer-pro`, request `SaveClip` and a `duration`. This saves the last 2 minutes, trimmed the same way as a dock button.

```json title="Request"
{
  "op": 6,
  "d": {
    "requestType": "CallVendorRequest",
    "requestId": "save-clip-1",
    "requestData": {
      "vendorName": "replay-buffer-pro",
      "requestType": "SaveClip",
      "requestData": { "duration": "2:00" }
    }
  }
}
```

With [obs-websocket-js](https://github.com/obs-websocket-community-projects/obs-websocket-js), the same call looks like this. The plugin's reply is the `responseData` field of the result.

```ts title="TypeScript"
import OBSWebSocket from 'obs-websocket-js';

const obs = new OBSWebSocket();
await obs.connect('ws://127.0.0.1:4455', 'your-password');

const { responseData: clip } = await obs.call('CallVendorRequest', {
  vendorName: 'replay-buffer-pro',
  requestType: 'SaveClip',
  requestData: { duration: '2:00' },
});

console.log(clip.accepted); // true if the save started
```

## Duration formats {#duration-formats}

Send `duration` as a number of seconds or as text in any of these forms. Case and surrounding spaces do not matter, and fractions are rounded to the nearest second.

| Form | Examples | Seconds |
| --- | --- | --- |
| Seconds | `120`, `"120"`, `"120.6"` | 120, 120, 121 |
| Minutes and seconds (`m:ss`) | `"5:22"`, `"5:22.6"`, `"90:00"` | 322, 323, 5400 |
| Hours, minutes and seconds (`h:mm:ss`) | `"1:05:00"` | 3900 |
| Units, largest first | `"90s"`, `"5m"`, `"1.5h"`, `"1h30m"`, `"5m 22s"`, `"2 min"` | 90, 300, 5400, 5400, 322, 120 |

### Rules {#duration-rules}

- **Range.** From 1 to 21600 seconds (6 hours) after rounding, so `"0.4"` is rejected and `"0.5"` saves 1 second.
- **Clock times.** One colon always means minutes and seconds, and two mean hours, minutes and seconds. Every part after the first colon has two digits, from `00` to `59`, so `5:2` is rejected.
- **Units.** `s`, `m` and `h`, also written `sec`, `secs`, `second`, `seconds`, `min`, `mins`, `minute`, `minutes`, `hr`, `hrs`, `hour` and `hours`. Each unit appears at most once.
- **Rejected.** Negative numbers, decimal commas (`5,5`), mixed forms (`1:30m`) and ISO 8601 durations (`PT5M`).

> [!NOTE]
> The older `durationSeconds` field still works and accepts only a whole JSON number of seconds. Send `duration` or `durationSeconds`, not both.

## Responses and errors {#responses}

The plugin answers as soon as the save starts or is refused. The obs-websocket request itself *still succeeds when `accepted` is `false`*, so check that field.

### Accepted {#accepted}

The save started.

```json title="Response"
{
  "accepted": true,
  "durationSeconds": 120,
  "requestedSeconds": 120,
  "clamped": false
}
```

| Field | Meaning |
| --- | --- |
| `durationSeconds` | The length being saved |
| `requestedSeconds` | How the plugin read your duration |
| `clamped` | `true` when the buffer was shorter than requested, so the whole buffer is saved |

### Refused {#errors}

Nothing was saved. `error` says why.

```json title="Response"
{ "accepted": false, "error": "buffer-inactive" }
```

| Error | Meaning |
| --- | --- |
| `invalid-duration` | Neither or both duration fields were sent, the duration is not in a form above, or it is outside 1 to 21600 seconds. |
| `buffer-inactive` | The replay buffer is not running. |
| `save-refused` | OBS would drop the save, for example because recording is paused. |
| `unavailable` | OBS is shutting down. |
| `timeout` | OBS was busy and did not start the save within 2 seconds. |

## Limits {#limits}

- **Accepted does not mean the file exists.** Trimming runs in the background after OBS writes the replay. Wait for the finished file, described in [where clips go](https://joshuapotter.github.io/replay-buffer-pro/usage/#where-clips-go).
- **No event says when a clip is ready.** Watch the folder instead. With [clips written from memory](https://joshuapotter.github.io/replay-buffer-pro/usage/#in-memory-clips), obs-websocket's own `ReplayBufferSaved` event is not sent either.
- **A request longer than the buffer saves the whole buffer.** The result has `"clamped": true`. The dock buttons refuse in that case.
- **OBS's own `SaveReplayBuffer` request is not trimmed.** It saves the full buffer, because it does not go through the plugin.

If obs-websocket is not available, the plugin logs a warning when it loads. The dock and hotkeys still work.
