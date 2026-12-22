# mfreadwrite.dll: source readers, which wait for decoders.
dll mfreadwrite.dll 0x18B200000

module mfdevice mfreadwrite
MFCreateSourceReaderFromMediaSource i32(ptr,ptr,ptr) partial
