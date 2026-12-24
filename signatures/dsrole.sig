# dsrole.dll: the part of netapi32.dll about the role in a domain, which programs also import from here.
dll dsrole.dll 0x18E600000

DsRoleGetPrimaryDomainInformation = netapi32.DsRoleGetPrimaryDomainInformation
DsRoleFreeMemory = netapi32.DsRoleFreeMemory
