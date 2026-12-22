# netapi32.dll: a computer in a workgroup, which shares nothing.
dll netapi32.dll 0x187000000

module small lmapibuf
NetApiBufferFree u32(ptr) implemented
NetGetJoinInformation u32(wstr,ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netgetjoininformation
NetGetAadJoinInformation i32(wstr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netgetaadjoininformation
NetFreeAadJoinInformation void(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netfreeaadjoininformation
NetShareEnum u32(wstr,u32,ptr,u32,ptr,ptr,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netshareenum
NetShareGetInfo u32(wstr,wstr,u32,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsharegetinfo
NetUserGetInfo u32(wstr,wstr,u32,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusergetinfo
DsRoleGetPrimaryDomainInformation u32(wstr,u32,ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dsrole/nf-dsrole-dsrolegetprimarydomaininformation
DsRoleFreeMemory void(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/dsrole/nf-dsrole-dsrolefreememory
Netbios u8(ptr) implemented https://learn.microsoft.com/en-us/windows/win32/api/nb30/nf-nb30-netbios

module sys_rest lmapibuf
NetApiBufferAllocate u32(u32,ptr) implemented
NetApiBufferSize u32(ptr,ptr) implemented
NetApiBufferReallocate u32(ptr,u32,ptr) implemented

module sys_rest
NetWkstaGetInfo u32(wstr,u32,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/lmwksta/nf-lmwksta-netwkstagetinfo
NetWkstaUserGetInfo u32(wstr,u32,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/lmwksta/nf-lmwksta-netwkstausergetinfo
NetWkstaSetInfo u32(wstr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmwksta/nf-lmwksta-netwkstasetinfo
NetWkstaUserSetInfo u32(wstr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmwksta/nf-lmwksta-netwkstausersetinfo
NetWkstaUserEnum u32(wstr,u32,ptr,u32,ptr,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmwksta/nf-lmwksta-netwkstauserenum
NetWkstaTransportAdd u32(ptr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmwksta/nf-lmwksta-netwkstatransportadd
NetWkstaTransportDel u32(ptr,ptr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmwksta/nf-lmwksta-netwkstatransportdel
NetWkstaTransportEnum = netapi32.NetShareEnum
NetServerGetInfo u32(wstr,u32,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netservergetinfo
NetServerSetInfo u32(wstr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netserversetinfo
NetServerEnum u32(wstr,u32,ptr,u32,ptr,ptr,u32,wstr,ptr) stub 6118 - https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netserverenum
NetServerDiskEnum u32(wstr,u32,ptr,u32,ptr,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netserverdiskenum
NetServerTransportAdd u32(ptr,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netservertransportadd
NetServerTransportAddEx u32(ptr,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netservertransportaddex
NetServerTransportDel u32(ptr,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netservertransportdel
NetServerTransportEnum = netapi32.NetShareEnum
NetServerComputerNameAdd u32(ptr,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netservercomputernameadd
NetServerComputerNameDel u32(ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netservercomputernamedel
NetUserEnum u32(wstr,u32,u32,ptr,u32,ptr,ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netuserenum
NetUserGetLocalGroups u32(wstr,wstr,u32,u32,ptr,u32,ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusergetlocalgroups
NetUserGetGroups u32(wstr,wstr,u32,ptr,u32,ptr,ptr) partial https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusergetgroups
NetUserAdd u32(wstr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netuseradd
NetUserDel u32(wstr,wstr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netuserdel
NetUserSetInfo u32(wstr,wstr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusersetinfo
NetUserSetGroups u32(wstr,wstr,u32,ptr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusersetgroups
NetUserChangePassword u32(wstr,wstr,wstr,wstr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netuserchangepassword
NetUserModalsGet u32(wstr,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusermodalsget
NetUserModalsSet u32(wstr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netusermodalsset
NetGroupAdd u32(wstr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgroupadd
NetGroupAddUser u32(wstr,wstr,wstr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgroupadduser
NetGroupDel u32(wstr,wstr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgroupdel
NetGroupDelUser u32(wstr,wstr,wstr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgroupdeluser
NetGroupEnum u32(wstr,u32,ptr,u32,ptr,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgroupenum
NetGroupGetInfo u32(wstr,wstr,u32,ptr) stub 2220 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgroupgetinfo
NetGroupGetUsers u32(wstr,wstr,u32,ptr,u32,ptr,ptr,ptr) stub 2220 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgroupgetusers
NetGroupSetInfo u32(wstr,wstr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgroupsetinfo
NetGroupSetUsers u32(wstr,wstr,u32,ptr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgroupsetusers
NetLocalGroupAdd u32(wstr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupadd
NetLocalGroupAddMembers u32(wstr,wstr,u32,ptr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupaddmembers
NetLocalGroupDel u32(wstr,wstr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupdel
NetLocalGroupDelMembers u32(wstr,wstr,u32,ptr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupdelmembers
NetLocalGroupEnum u32(wstr,u32,ptr,u32,ptr,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupenum
NetLocalGroupGetInfo u32(wstr,wstr,u32,ptr) stub 2220 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupgetinfo
NetLocalGroupGetMembers u32(wstr,wstr,u32,ptr,u32,ptr,ptr,ptr) stub 2220 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupgetmembers
NetLocalGroupSetInfo u32(wstr,wstr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupsetinfo
NetLocalGroupSetMembers u32(wstr,wstr,u32,ptr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupsetmembers
NetQueryDisplayInformation u32(wstr,u32,u32,u32,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netquerydisplayinformation
NetGetDisplayInformationIndex u32(wstr,u32,wstr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgetdisplayinformationindex
NetGetDCName u32(wstr,wstr,ptr) stub 2453 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgetdcname
NetGetAnyDCName u32(wstr,wstr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netgetanydcname
NetValidatePasswordPolicy u32(wstr,ptr,u32,ptr,ptr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netvalidatepasswordpolicy
NetValidatePasswordPolicyFree u32(ptr) stub 0 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netvalidatepasswordpolicyfree
NetAddServiceAccount status(wstr,wstr,wstr,u32) stub 0xC0000022 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netaddserviceaccount
NetRemoveServiceAccount status(wstr,wstr,u32) stub 0xC0000022 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netremoveserviceaccount
NetIsServiceAccount status(wstr,wstr,ptr) stub 0xC0000022 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netisserviceaccount
NetShareAdd u32(wstr,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netshareadd
NetShareDel u32(wstr,wstr,u32) stub 2310 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsharedel
NetShareCheck u32(wstr,wstr,ptr) stub 2311 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsharecheck
NetShareSetInfo u32(wstr,wstr,u32,ptr,ptr) stub 2310 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsharesetinfo
NetSessionEnum u32(wstr,wstr,wstr,u32,ptr,u32,ptr,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsessionenum
NetSessionDel u32(wstr,wstr,wstr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsessiondel
NetSessionGetInfo u32(wstr,wstr,wstr,u32,ptr) stub 2312 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsessiongetinfo
NetConnectionEnum u32(wstr,wstr,u32,ptr,u32,ptr,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netconnectionenum
NetFileEnum u32(wstr,wstr,wstr,u32,ptr,u32,ptr,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netfileenum
NetFileClose u32(wstr,u32) stub 2314 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netfileclose
NetFileGetInfo u32(wstr,u32,u32,ptr) stub 2314 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netfilegetinfo
NetUseEnum = netapi32.NetShareEnum
NetUseAdd u32(wstr,u32,ptr,ptr) stub 67 - https://learn.microsoft.com/en-us/windows/win32/api/lmuse/nf-lmuse-netuseadd
NetUseDel u32(wstr,wstr,u32) stub 2250 - https://learn.microsoft.com/en-us/windows/win32/api/lmuse/nf-lmuse-netusedel
NetUseGetInfo u32(wstr,wstr,u32,ptr) stub 2250 - https://learn.microsoft.com/en-us/windows/win32/api/lmuse/nf-lmuse-netusegetinfo
NetJoinDomain u32(wstr,wstr,wstr,wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netjoindomain
NetUnjoinDomain u32(wstr,wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netunjoindomain
NetRenameMachineInDomain u32(wstr,wstr,wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netrenamemachineindomain
NetValidateName u32(wstr,wstr,wstr,wstr,i32) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netvalidatename
NetGetJoinableOUs u32(wstr,wstr,wstr,wstr,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netgetjoinableous
NetEnumerateComputerNames u32(wstr,i32,u32,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netenumeratecomputernames
NetAddAlternateComputerName u32(wstr,wstr,wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netaddalternatecomputername
NetRemoveAlternateComputerName u32(wstr,wstr,wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netremovealternatecomputername
NetSetPrimaryComputerName u32(wstr,wstr,wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netsetprimarycomputername
NetProvisionComputerAccount u32(wstr,wstr,wstr,wstr,u32,ptr,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netprovisioncomputeraccount
NetRequestOfflineDomainJoin u32(ptr,u32,u32,wstr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netrequestofflinedomainjoin
NetMessageBufferSend u32(wstr,wstr,wstr,ptr,u32) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmmsg/nf-lmmsg-netmessagebuffersend
NetMessageNameAdd u32(wstr,wstr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmmsg/nf-lmmsg-netmessagenameadd
NetMessageNameDel u32(wstr,wstr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmmsg/nf-lmmsg-netmessagenamedel
NetMessageNameEnum u32(wstr,u32,ptr,u32,ptr,ptr,ptr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmmsg/nf-lmmsg-netmessagenameenum
NetMessageNameGetInfo u32(wstr,wstr,u32,ptr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmmsg/nf-lmmsg-netmessagenamegetinfo
NetScheduleJobAdd u32(wstr,ptr,ptr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmat/nf-lmat-netschedulejobadd
NetScheduleJobDel u32(wstr,u32,u32) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmat/nf-lmat-netschedulejobdel
NetScheduleJobEnum u32(wstr,ptr,u32,ptr,ptr,ptr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmat/nf-lmat-netschedulejobenum
NetScheduleJobGetInfo u32(wstr,u32,ptr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmat/nf-lmat-netschedulejobgetinfo
NetAlertRaise u32(wstr,ptr,u32) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmalert/nf-lmalert-netalertraise
NetAlertRaiseEx u32(wstr,ptr,u32,wstr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmalert/nf-lmalert-netalertraiseex
NetStatisticsGet u32(ptr,ptr,u32,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmstats/nf-lmstats-netstatisticsget
NetRemoteTOD u32(wstr,ptr) stub 53 - https://learn.microsoft.com/en-us/windows/win32/api/lmremutl/nf-lmremutl-netremotetod
NetRemoteComputerSupports u32(wstr,u32,ptr) stub 53 - https://learn.microsoft.com/en-us/windows/win32/api/lmremutl/nf-lmremutl-netremotecomputersupports
NetDfsGetInfo u32(wstr,wstr,wstr,u32,ptr) stub 2662 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsgetinfo
NetDfsEnum u32(wstr,u32,u32,ptr,ptr,ptr) stub 2662 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsenum
NetDfsAdd u32(wstr,wstr,wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsadd
NetDfsRemove u32(wstr,wstr,wstr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsremove
NetDfsGetClientInfo u32(wstr,wstr,wstr,u32,ptr) stub 2662 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsgetclientinfo
NetDfsSetInfo u32(wstr,wstr,wstr,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfssetinfo
NetDfsSetClientInfo u32(wstr,wstr,wstr,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfssetclientinfo
DsGetDcNameW u32(wstr,wstr,ptr,wstr,u32,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetdcnamew
DsGetDcNameA u32(str,str,ptr,str,u32,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetdcnamea
DsGetSiteNameW u32(wstr,ptr) stub 1919 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetsitenamew
DsGetSiteNameA u32(str,ptr) stub 1919 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetsitenamea
DsGetDcSiteCoverageW u32(wstr,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetdcsitecoveragew
DsGetDcSiteCoverageA u32(str,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetdcsitecoveragea
DsGetDcOpenW u32(wstr,u32,wstr,ptr,wstr,u32,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetdcopenw
DsGetDcOpenA u32(str,u32,str,ptr,str,u32,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetdcopena
DsGetDcNextW u32(handle,ptr,ptr,ptr) stub 259 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetdcnextw
DsGetDcNextA u32(handle,ptr,ptr,ptr) stub 259 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetdcnexta
DsGetDcCloseW void(handle) stub 0 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetdcclosew
DsEnumerateDomainTrustsW u32(wstr,u32,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsenumeratedomaintrustsw
DsEnumerateDomainTrustsA u32(str,u32,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsenumeratedomaintrustsa
DsAddressToSiteNamesW u32(wstr,u32,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsaddresstositenamesw
DsAddressToSiteNamesA u32(str,u32,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsaddresstositenamesa
DsValidateSubnetNameW u32(wstr) stub 87 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsvalidatesubnetnamew
DsValidateSubnetNameA u32(str) stub 87 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsvalidatesubnetnamea

module sys_rest -
NetAuditClear u32(wstr,wstr,wstr) stub 50 -
NetAuditRead u32(wstr,wstr,ptr,u32,ptr,u32,u32,ptr,u32,ptr,ptr) stub 50 -
NetAuditWrite u32(u32,ptr,u32,wstr,ptr) stub 50 -
NetErrorLogClear u32(wstr,wstr,ptr) stub 50 -
NetErrorLogRead u32(wstr,wstr,ptr,u32,ptr,u32,u32,ptr,u32,ptr,ptr) stub 50 -
NetErrorLogWrite u32(ptr,u32,wstr,ptr,u32,ptr,u32,ptr) stub 50 -
NetConfigGet u32(wstr,wstr,wstr,ptr) stub 50 -
NetConfigGetAll u32(wstr,wstr,ptr) stub 50 -
NetConfigSet u32(wstr,wstr,wstr,u32,u32,ptr,u32) stub 50 -
NetServiceControl u32(wstr,wstr,u32,u32,ptr) stub 50 -
NetServiceEnum u32(wstr,u32,ptr,u32,ptr,ptr,ptr) stub 50 -
NetServiceGetInfo u32(wstr,wstr,u32,ptr) stub 50 -
NetServiceInstall u32(wstr,wstr,u32,ptr,ptr) stub 50 -
NetAccessAdd u32(wstr,u32,ptr,ptr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netaccessadd
NetAccessDel u32(wstr,wstr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netaccessdel
NetAccessEnum u32(wstr,wstr,u32,u32,ptr,u32,ptr,ptr,ptr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netaccessenum
NetAccessGetInfo u32(wstr,wstr,u32,ptr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netaccessgetinfo
NetAccessGetUserPerms u32(wstr,wstr,wstr,ptr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netaccessgetuserperms
NetAccessSetInfo u32(wstr,wstr,u32,ptr,ptr) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netaccesssetinfo
NetLocalGroupAddMember u32(wstr,wstr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupaddmember
NetLocalGroupDelMember u32(wstr,wstr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netlocalgroupdelmember
NetEnumerateServiceAccounts status(wstr,u32,ptr,ptr) stub 0xC0000022 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netenumerateserviceaccounts
NetQueryServiceAccount status(wstr,wstr,u32,ptr) stub 0xC0000022 - https://learn.microsoft.com/en-us/windows/win32/api/lmaccess/nf-lmaccess-netqueryserviceaccount
NetServerAliasAdd u32(wstr,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netserveraliasadd
NetServerAliasDel u32(wstr,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netserveraliasdel
NetServerAliasEnum u32(wstr,u32,ptr,u32,ptr,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmserver/nf-lmserver-netserveraliasenum
NetShareDelEx u32(wstr,u32,ptr) stub 2310 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsharedelex
NetShareDelSticky u32(wstr,wstr,u32) stub 2310 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netsharedelsticky
NetShareEnumSticky u32(wstr,u32,ptr,u32,ptr,ptr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmshare/nf-lmshare-netshareenumsticky
NetDfsAddFtRoot u32(wstr,wstr,wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsaddftroot
NetDfsAddRootTarget u32(wstr,wstr,u32,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsaddroottarget
NetDfsAddStdRoot u32(wstr,wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsaddstdroot
NetDfsRemoveFtRoot u32(wstr,wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsremoveftroot
NetDfsRemoveFtRootForced u32(wstr,wstr,wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsremoveftrootforced
NetDfsRemoveRootTarget u32(wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsremoveroottarget
NetDfsRemoveStdRoot u32(wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsremovestdroot
NetDfsMove u32(wstr,wstr,u32) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsmove
NetDfsGetSecurity u32(wstr,u32,ptr,ptr) stub 2662 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsgetsecurity
NetDfsSetSecurity u32(wstr,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfssetsecurity
NetDfsGetFtContainerSecurity u32(wstr,u32,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsgetftcontainersecurity
NetDfsSetFtContainerSecurity u32(wstr,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfssetftcontainersecurity
NetDfsGetStdContainerSecurity u32(wstr,u32,ptr,ptr) stub 2662 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsgetstdcontainersecurity
NetDfsSetStdContainerSecurity u32(wstr,u32,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfssetstdcontainersecurity
NetDfsGetSupportedNamespaceVersion u32(i32,wstr,ptr) stub 2662 - https://learn.microsoft.com/en-us/windows/win32/api/lmdfs/nf-lmdfs-netdfsgetsupportednamespaceversion
NetCreateProvisioningPackage u32(ptr,ptr,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netcreateprovisioningpackage
NetRequestProvisioningPackageInstall u32(ptr,u32,u32,wstr,ptr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/lmjoin/nf-lmjoin-netrequestprovisioningpackageinstall
DsAddressToSiteNamesExW u32(wstr,u32,ptr,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsaddresstositenamesexw
DsAddressToSiteNamesExA u32(str,u32,ptr,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsaddresstositenamesexa
DsDeregisterDnsHostRecordsW u32(wstr,wstr,ptr,ptr,wstr) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsderegisterdnshostrecordsw
DsDeregisterDnsHostRecordsA u32(str,str,ptr,ptr,str) stub 5 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsderegisterdnshostrecordsa
DsGetForestTrustInformationW u32(wstr,wstr,u32,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsgetforesttrustinformationw
DsMergeForestTrustInformationW u32(wstr,ptr,ptr,ptr) stub 1355 - https://learn.microsoft.com/en-us/windows/win32/api/dsgetdc/nf-dsgetdc-dsmergeforesttrustinformationw
DavAddConnection u32(ptr,wstr,wstr,wstr,ptr,u32) stub 50 - https://learn.microsoft.com/en-us/windows/win32/api/davclnt/nf-davclnt-davaddconnection
DavDeleteConnection u32(handle) stub 6 - https://learn.microsoft.com/en-us/windows/win32/api/davclnt/nf-davclnt-davdeleteconnection
DavFlushFile u32(handle) stub 6 - https://learn.microsoft.com/en-us/windows/win32/api/davclnt/nf-davclnt-davflushfile
DavGetExtendedError u32(handle,ptr,ptr,ptr) stub 6 - https://learn.microsoft.com/en-us/windows/win32/api/davclnt/nf-davclnt-davgetextendederror
DavGetHTTPFromUNCPath u32(wstr,ptr,ptr) stub 87 - https://learn.microsoft.com/en-us/windows/win32/api/davclnt/nf-davclnt-davgethttpfromuncpath
DavGetUNCFromHTTPPath u32(wstr,ptr,ptr) stub 87 - https://learn.microsoft.com/en-us/windows/win32/api/davclnt/nf-davclnt-davgetuncfromhttppath
