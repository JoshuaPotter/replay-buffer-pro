"""Decodes a saved clip from start to end and measures it."""

from dataclasses import dataclass

import av

BRIGHT = 128


@dataclass
class Clip:
    seconds: float
    starts_on_keyframe: bool
    audio_offset: float  # How long after the picture the sound starts
    bright_seconds: float  # How long the picture at the end has been bright


def inspect(path):
    """Fails if any frame of the clip can't be decoded."""
    with av.open(str(path)) as media:
        seconds = media.duration / av.time_base
        video, audio = media.streams.video[0], media.streams.audio[0]
        first, last, bright_since, keyframe = None, None, None, False
        sound = None
        for frame in media.decode(video, audio):
            if isinstance(frame, av.AudioFrame):
                sound = frame.time if sound is None else sound
                continue
            if first is None:
                first, keyframe = frame.time, frame.key_frame
            last = frame.time
            luma = memoryview(frame.planes[0])[0]
            if luma < BRIGHT:
                bright_since = None
            elif bright_since is None:
                bright_since = frame.time
    assert first is not None and sound is not None, f"{path} has no picture or no sound"
    return Clip(seconds, keyframe, sound - first, last - bright_since if bright_since is not None else 0.0)
