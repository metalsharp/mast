# msasn1.dll: Windows' library for ASN.1. Microsoft documents none of its functions, so it has none. Programs load it before they check
# a signature, so that no other file of its name is taken: NVIDIA's NGX does, and trusts no core for DLSS where it is missing.
dll msasn1.dll 0x191400000
