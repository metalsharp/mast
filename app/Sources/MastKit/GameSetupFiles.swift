// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

import Foundation

/// What `GameSetup` downloads: each from its maker, at one version, and used only if it is the very file that was tried.
extension GameSetup {
    struct Archive: Sendable {
        let name: String
        let file: Release.Asset
        init(_ name: String, _ address: String, size: Int64, digest: String) {
            self.name = name
            file = Release.Asset(name: URL(string: address)!.lastPathComponent, size: size, browser_download_url: URL(string: address)!, digest: "sha256:" + digest)
        }
    }
    /// Files of a repository at one commit: a line for each, with its size, its SHA-256 and its path.
    struct Shaders: Sendable {
        let name: String
        let files: [(path: String, file: Release.Asset)]
        init(name: String, base: String, table: String) {
            self.name = name
            files = table.split(separator: "\n").map { line in
                let words = line.split(separator: " ").map(String.init)
                return (words[2], Release.Asset(name: words[2], size: Int64(words[0])!, browser_download_url: URL(string: base + words[2])!, digest: "sha256:" + words[1]))
            }
        }
        var size: Int64 { files.reduce(0) { $0 + $1.file.size } }
    }

    static let dgVoodoo = Archive("dgVoodoo", "https://github.com/dege-diosg/dgVoodoo2/releases/download/v2.87.8/dgVoodoo2_87_8.zip",
                                  size: 9_492_099, digest: "8f711a0cadd8d9b74a5092c2cc2805a07c5ace9940d5acd5e2eaf8007c979b9f")
    static let reShade = Archive("ReShade", "https://reshade.me/downloads/ReShade_Setup_6.9.1_Addon.exe",
                                 size: 4_426_008, digest: "bbc176d567b1c4f68b91f1362fb24f3f607104a494f431d99427c2d819551f5a")
    static let aeonSR = Archive("AeonSR", "https://github.com/BarbatosAWLS/AeonSR/releases/download/v1.4.0/AeonSR-v1.4.0.zip",
                                size: 161_190_987, digest: "c60bd3d6d7ea5117744faeef264c71c659bb39e34ea38a816bb4695e56089cba")
    static let headers = Shaders(name: "ReShade", base: "https://raw.githubusercontent.com/crosire/reshade-shaders/fd0022170615ce0d8162d219bff07232fa6dd84f/", table: """
        4250 6dabfbbaf968c3871905d2ea17f96572ff7b1cec01310b5d0e5252b66b30174f Shaders/ReShade.fxh
        9930 78adf672df47460297eb9fe6dd238d2aafa24510b52b84feb1a745dff70eb901 Shaders/ReShadeUI.fxh
        """)
    static let lumenite = Shaders(name: "LumeniteFX", base: "https://raw.githubusercontent.com/lumenitefx/LumeniteFX/36af482b2c5e562c2e8d8e5bb387c481336dc695/", table: """
        7811 116d3c41cd48f7787a2ed87eefc65fb2d9083fc1ab609766a3fbcca3e62649a6 Shaders/include/lumenite_ColorManagement.fxh
        1843 736e3f39fc0c48a405c4d10b0d158502009db940e2673ff778e6b919d3c1a55f Shaders/include/lumenite_Compute.fxh
        3270 8826d613944be27e14095982b20098fff6d45e91c7d4028473c2f5b784c80028 Shaders/include/lumenite_Helpers.fxh
        3523 709ec414649b74e573ca0f12a5ef25998d332238f7cab14a3d91053c8d388cab Shaders/include/lumenite_Projections.fxh
        33708 8fe654357d43558c37976ba6936069c451cd466a7878891a859fad4de4bda798 Shaders/lumenite_AnamorphicBloom.fx
        88710 95fdd83c188d46daf106a365a3d4a7ed495c5ed8fb0fc4a61566be4e2c4ed657 Shaders/lumenite_Kernel.fx
        22526 25927a51f3f95149c85a0f9e6a423e1b48bd439569379fcbbfdbeb843e24081c Shaders/lumenite_LSAO.fx
        56520 525fd53485cc7ec10e0cabe72e5497411de830b40de95aae496565aab72342d4 Shaders/lumenite_LSGI.fx
        17075 79d9fc8d166a5955ad5c3c79662cdb7800ad1f18ea2cc72e1fcceb22ee255a37 Shaders/lumenite_PocketAO.fx
        20488 9b95b5dacf1ee7ed50d2357e66dc0cf0d21ba192422ff3575f6d74b1d3f93271 Shaders/lumenite_PocketMotion.fx
        33968 2fe8bf2fdefb16ef88563832190df9ca9264a941f7a6ec2a4a6528ffc0bcdcb1 Shaders/lumenite_PocketRT.fx
        15419 ea9536e7b6ebb0f5fe0f2310ca31c7da7fc27983f056b8b6333e7b421e3b6c44 Shaders/lumenite_SSSR.fx
        21300 2d9261686a83131af838692bf7273d24a85ead8d9047f943d1227757608ecd4e Shaders/lumenite_TRAA.fx
        1460251 66de0387ca45a7fd6233e70a4b0a198dbadba16ea7d421820d4630b766a45899 Textures/lumenite_lensdust.png
        """)
    static let radiant = Shaders(name: "RadiantGI", base: "https://raw.githubusercontent.com/BlueSkyDefender/AstrayFX/59bae8b33e34f37a8e521e666864085ccbf08535/", table: """
        91368 681671d26a1c3798ee3693bbc9c11f2e3fc1646e8bc6cb12ebb498404cf93e88 Shaders/RadiantGI.fx
        """)
    /// The part of iMMERSE that is free. It is for who has no Pro or Ultimate.
    static let immerse = Shaders(name: "iMMERSE", base: "https://raw.githubusercontent.com/martymcmodding/iMMERSE/f57d3afa1ebe5d1fd6152d4f6fb9a2e75bd1d1cb/", table: """
        8871 2052c6268c5647f67ab5a04d1147fbd0fe15bb9f597a644cc72a06c65df88e3f Shaders/MartysMods/mmx_bxdf.fxh
        2436 d59bec69f2aa19f93cc4972fc67da257b94db69675bf730bb1d0ed4c6c029566 Shaders/MartysMods/mmx_camera.fxh
        5704 c5a6ddf47a3896b9c439c440ba3dfe145864d896d89cd78d60d653165b04201e Shaders/MartysMods/mmx_colorspaces.fxh
        2565 1425c64bef0ba76875636c6aec17f1ce877b434f6ed354cf24b6da72107c4001 Shaders/MartysMods/mmx_debug.fxh
        3951 34efa062ffb5819ae89855e18060872ab8c50e8c13cf32127e1d49a4b62057e5 Shaders/MartysMods/mmx_deferred.fxh
        4174 14d747980ff5d0e7197be4e1196361eb51716fd813684ead0fefac23d7ec3dca Shaders/MartysMods/mmx_depth.fxh
        9124 98cd9d4254ce7fe1da856e649804d672bf009e448f0b87f18aeba5fd596da9a3 Shaders/MartysMods/mmx_fft.fxh
        11304 ecbff2770f0c3aa72442c4f42512c23a23c14759794c71c2f5787f24688f9d30 Shaders/MartysMods/mmx_global.fxh
        2751 f5c7490c8d5bc85adab0fd368dfa857089e766d554273175d91f31d6ae841729 Shaders/MartysMods/mmx_harmonics.fxh
        2365 4c1bf89bb3881434aeffca4e7afa03355bf7e461e7438569fda5af9c45e8237d Shaders/MartysMods/mmx_hash.fxh
        2175 4564cd9ba6dd12d4ee24f03291d05ae3477c6e5b21ad64e3a948560c8644dbef Shaders/MartysMods/mmx_input.fxh
        11756 775014fcb7e37a1c60311c817ee3fc517346e19721cd131b3d3f644f755ef034 Shaders/MartysMods/mmx_math.fxh
        6365 58dac456c2ed37f3f79b58432fc71769b2c8a2ca637671998597cbb2131f362b Shaders/MartysMods/mmx_qmc.fxh
        3606 3ac268e3581a5057fdb45d40ae63a9190174da06e3d3e9c8c50acc86b4a2c46f Shaders/MartysMods/mmx_sfc.fxh
        5271 b263d2d9c1c97d642547036cf1a0cd6d80c2230c8709f4582aff017fb2f73248 Shaders/MartysMods/mmx_texture.fxh
        20101 5802367eef68052a592b3bc5e23be2cc62023f908d46a57abb22a4db7ec10f91 Shaders/MartysMods_FILMGRAIN.fx
        64226 fbe62772ad6782f5c8126f73470ae586f5395455719ad90b1287e8bb57b7b033 Shaders/MartysMods_LAUNCHPAD.fx
        33299 1a4380dcba3b365ca53e52f6130b89e8c4ec71f772a06c00d433d4bc0a831734 Shaders/MartysMods_MXAO.fx
        9064 c6a75d1f6bec660b991795d449e48dd92b664832f9eeeef0401d328a4e35821d Shaders/MartysMods_SHARPEN.fx
        41836 43ec8f7f397648775dc3e5ab6fab879d056298fa7509cbd3a2640c4da29747b2 Shaders/MartysMods_SMAA.fx
        23689 3f99de4727a09b5e584abe6df71877759a0bbc64ae3af069947e6eb476199aa3 Shaders/MartysMods_SOLARIS.fx
        29012 fc32b4d55e2f0dc74490f9b507b35133a267e725bc299bf8a3e4ae3b19669c3b Textures/AreaLUT.png
        190174 0b781553f3fe3ba74ab6dad8d759f3c2a07da67371a7a1355e6ba738864b53b0 Textures/iMMERSE_bluenoise_opt.png
        768137 39f098bf2edc84aced80c444095f22f3929510fc1c87b6208156baa07e0cf3c5 Textures/iMMERSE_bluenoise_temporal.png
        """)
}
