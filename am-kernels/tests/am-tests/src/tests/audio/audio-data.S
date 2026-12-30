.section .data
.global audio_payload, audio_payload_end
.p2align 3
audio_payload:
/* Signed 16-bit impulse and silence: span several device writes without
 * requiring a recording in the source tree. */
.short 12000, -12000
.zero 15996
audio_payload_end:
