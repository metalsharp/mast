# D3D12Core.dll: on Windows d3d12.dll loads it, from System32 or from the folder that a game names for the Agility SDK, and it is what
# Direct3D 12 is made of. Games look whether it is there: GTA V Enhanced says that it can't start Direct3D 12 if it isn't. With Mast an
# engine has all of it as d3d12.dll, which brings this one along, see `companions` in runtime/src/module.rt.
dll d3d12core.dll 0x191800000

# The release of the Agility SDK, which programs that were made with one compare with their own. `companions` sets it.
data D3D12SDKVersion 4

D3D12GetInterface = d3d12.D3D12GetInterface
