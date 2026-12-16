// VP9 is decoded by Venus; AV1 has no hardware decoder on SDM845.
pref("media.mediasource.vp9.enabled", true);
pref("media.av1.enabled", false);
// A few late frames after starting or seeking must not switch the whole
// playback to software decoding.
pref("media.ffmpeg.disable-software-fallback", true);
