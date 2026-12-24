# sas.dll: the keys Ctrl+Alt+Del, which only a service may send.
dll sas.dll 0x18D800000

module lockdown sas
SendSAS void(bool) implemented
