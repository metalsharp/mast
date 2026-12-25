# WMVCore.dll: Windows Media Format. Mast doesn't decode or write Windows Media (docs/specification.md), so every function says that it isn't
# implemented, as a program is told of a reader or writer that can't be made. The DLL itself is there because programs look for it before they
# start: Rockstar's launcher takes a Windows without it for one without Windows Media Player, and starts no game.
dll wmvcore.dll 0x191600000

module wmformat wmsdkidl
WMCreateReader i32(ptr,u32,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreatereader
WMCreateSyncReader i32(ptr,u32,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreatesyncreader
WMCreateWriter i32(ptr,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreatewriter
WMCreateEditor i32(ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreateeditor
WMCreateIndexer i32(ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreateindexer
WMCreateBackupRestorer i32(ptr,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreatebackuprestorer
WMCreateProfileManager i32(ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreateprofilemanager
WMCreateWriterFileSink i32(ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreatewriterfilesink
WMCreateWriterNetworkSink i32(ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreatewriternetworksink
WMCreateWriterPushSink i32(ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreatewriterpushsink
WMIsContentProtected i32(wstr,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmiscontentprotected
WMCreateDeviceRegistration i32(ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreatedeviceregistration
WMCreateDRMTranscryptor i32(ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreatedrmtranscryptor
WMCreateLicenseRevocationAgent i32(ptr,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkidl/nf-wmsdkidl-wmcreatelicenserevocationagent
WMCheckURLExtension i32(wstr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkvalidate/nf-wmsdkvalidate-wmcheckurlextension
WMCheckURLScheme i32(wstr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkvalidate/nf-wmsdkvalidate-wmcheckurlscheme
WMIsAvailableOffline i32(wstr,wstr,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkvalidate/nf-wmsdkvalidate-wmisavailableoffline
WMValidateData i32(ptr,ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/api/wmsdkvalidate/nf-wmsdkvalidate-wmvalidatedata
WMCreateCertificate i32(ptr) stub 0x80004001 - https://learn.microsoft.com/en-us/previous-versions/windows/desktop/legacy/dd757745%28v=vs.85%29
