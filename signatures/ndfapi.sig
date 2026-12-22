# ndfapi.dll: diagnosis of the network, which isn't there: E_NOTIMPL.
dll ndfapi.dll 0x189000000

module small ndfapi
NdfCreateWebIncident i32(wstr,ptr) stub 0x80004001 -
NdfExecuteDiagnosis i32(handle,handle) stub 0x80070057 -
NdfCloseIncident i32(handle) stub 0x80070057 -
