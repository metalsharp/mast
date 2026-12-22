# msi.dll: Windows Installer, see runtime/src/msi.rt and the files beside it. The numbers of the functions that have one are
# interoperability facts, as PROVENANCE.md says of such: programs import these by number.
dll msi.dll 0x18C600000

module msi msiquery
MsiCloseHandle u32(u32) @8 implemented
MsiCloseAllHandles u32() @7 implemented
MsiGetLastErrorRecord u32() @48 implemented
MsiOpenDatabaseW u32(wstr,ptr,ptr) @92 implemented
MsiOpenDatabaseA u32(str,ptr,ptr) @91 implemented
MsiDatabaseCommit u32(u32) @20 implemented
MsiGetDatabaseState u32(u32) @52 implemented
MsiDatabaseOpenViewW u32(u32,wstr,ptr) @32 implemented
MsiDatabaseOpenViewA u32(u32,str,ptr) @31 implemented
MsiViewExecute u32(u32,u32) @159 implemented
MsiViewFetch u32(u32,ptr) @160 implemented
MsiViewClose u32(u32) @158 implemented
MsiViewModify u32(u32,u32,u32) @163 partial
MsiViewGetColumnInfo u32(u32,ptr,ptr) @166 implemented
MsiViewGetErrorW u32(u32,ptr,ptr) @162 partial
MsiViewGetErrorA u32(u32,ptr,ptr) @161 partial
MsiDatabaseGetPrimaryKeysW u32(u32,wstr,ptr) @26 implemented
MsiDatabaseGetPrimaryKeysA u32(u32,str,ptr) @25 implemented
MsiDatabaseIsTablePersistentW u32(u32,wstr) @165 implemented
MsiDatabaseIsTablePersistentA u32(u32,str) @164 implemented
MsiCreateRecord u32(u32) @17 implemented
MsiRecordClearData u32(u32) @167 implemented
MsiRecordGetFieldCount u32(u32) @115 implemented
MsiRecordDataSize u32(u32,u32) @114 implemented
MsiRecordIsNull u32(u32,u32) @119 implemented
MsiRecordGetInteger u32(u32,u32) @116 implemented
MsiRecordSetInteger u32(u32,u32,i32) @121 implemented
MsiRecordGetStringW u32(u32,u32,ptr,ptr) @118 implemented
MsiRecordGetStringA u32(u32,u32,ptr,ptr) @117 implemented
MsiRecordSetStringW u32(u32,u32,ptr) @125 implemented
MsiRecordSetStringA u32(u32,u32,ptr) @124 implemented
MsiRecordSetStreamW u32(u32,u32,wstr) @123 implemented
MsiRecordSetStreamA u32(u32,u32,str) @122 implemented
MsiRecordReadStream u32(u32,u32,ptr,ptr) @120 implemented
MsiGetSummaryInformationW u32(u32,wstr,u32,ptr) @78 implemented
MsiGetSummaryInformationA u32(u32,str,u32,ptr) @77 implemented
MsiSummaryInfoGetPropertyCount u32(u32,ptr) @149 implemented
MsiSummaryInfoGetPropertyW u32(u32,u32,ptr,ptr,ptr,ptr,ptr) @150 implemented
MsiSummaryInfoGetPropertyA u32(u32,u32,ptr,ptr,ptr,ptr,ptr) @148 implemented
MsiSummaryInfoSetPropertyW u32(u32,u32,u32,i32,ptr,wstr) @153 implemented
MsiSummaryInfoSetPropertyA u32(u32,u32,u32,i32,ptr,str) @152 implemented
MsiSummaryInfoPersist u32(u32) @151 implemented
MsiGetPropertyW u32(u32,wstr,ptr,ptr) @74 implemented
MsiGetPropertyA u32(u32,str,ptr,ptr) @73 implemented
MsiGetTargetPathW u32(u32,wstr,ptr,ptr) @80 implemented
MsiGetTargetPathA u32(u32,str,ptr,ptr) @79 implemented
MsiGetSourcePathW u32(u32,wstr,ptr,ptr) @76 implemented
MsiGetSourcePathA u32(u32,str,ptr,ptr) @75 implemented
MsiSetPropertyW u32(u32,wstr,wstr) @145 implemented
MsiSetPropertyA u32(u32,str,str) @144 implemented
MsiSetTargetPathW u32(u32,wstr,wstr) @147 implemented
MsiSetTargetPathA u32(u32,str,str) @146 implemented
MsiGetActiveDatabase u32(u32) @49 implemented
MsiDoActionW u32(u32,wstr) @34 implemented
MsiDoActionA u32(u32,str) @33 implemented
MsiSequenceW u32(u32,wstr,i32) @133 implemented
MsiSequenceA u32(u32,str,i32) @132 implemented
MsiEvaluateConditionW u32(u32,ptr) @47 implemented
MsiEvaluateConditionA u32(u32,ptr) @46 implemented
MsiProcessMessage u32(u32,u32,u32) @103 implemented
MsiFormatRecordW u32(u32,u32,ptr,ptr) @171 implemented
MsiFormatRecordA u32(u32,u32,ptr,ptr) @170 implemented
MsiGetLanguage u32(u32) @63 implemented
MsiGetMode u32(u32,u32) @64 implemented
MsiSetMode u32(u32,u32,bool) @143 implemented
MsiSetInstallLevel u32(u32,u32) @140 implemented
MsiVerifyDiskSpace u32(u32) @142 partial
MsiGetFeatureStateW u32(u32,wstr,ptr,ptr) @58 implemented
MsiGetFeatureStateA u32(u32,str,ptr,ptr) @57 implemented
MsiGetComponentStateW u32(u32,wstr,ptr,ptr) @51 implemented
MsiGetComponentStateA u32(u32,str,ptr,ptr) @50 implemented
MsiSetFeatureStateW u32(u32,wstr,u32) @139 implemented
MsiSetFeatureStateA u32(u32,str,u32) @138 implemented
MsiSetComponentStateW u32(u32,wstr,u32) @135 implemented
MsiSetComponentStateA u32(u32,str,u32) @134 implemented
MsiGetFeatureValidStatesW u32(u32,wstr,ptr) @62 implemented
MsiGetFeatureValidStatesA u32(u32,str,ptr) @61 implemented
MsiGetFeatureCostW u32(u32,wstr,u32,u32,ptr) @54 implemented
MsiGetFeatureCostA u32(u32,str,u32,u32,ptr) @53 implemented
MsiGetFeatureInfoW u32(u32,wstr,ptr,ptr,ptr,ptr,ptr) @56 implemented
MsiGetFeatureInfoA u32(u32,str,ptr,ptr,ptr,ptr,ptr) @55 implemented
MsiGetProductPropertyW u32(u32,wstr,ptr,ptr) @72 implemented
MsiGetProductPropertyA u32(u32,str,ptr,ptr) @71 implemented
MsiOpenPackageW u32(wstr,ptr) @94 implemented
MsiOpenPackageA u32(str,ptr) @93 implemented
MsiOpenPackageExW u32(wstr,u32,ptr) @232 partial
MsiOpenPackageExA u32(str,u32,ptr) @231 partial
MsiOpenProductW u32(wstr,ptr) @96 implemented
MsiOpenProductA u32(str,ptr) @95 implemented

module msi_product msi
MsiQueryProductStateW i32(wstr) @113 implemented
MsiQueryProductStateA i32(str) @112 implemented
MsiGetProductInfoW u32(wstr,wstr,ptr,ptr) @70 implemented
MsiGetProductInfoA u32(str,str,ptr,ptr) @67 implemented
MsiGetProductInfoExW u32(wstr,wstr,u32,wstr,ptr,ptr) implemented
MsiGetProductInfoExA u32(str,str,u32,str,ptr,ptr) implemented
MsiEnumProductsW u32(u32,ptr) @45 implemented
MsiEnumProductsA u32(u32,ptr) @44 implemented
MsiEnumProductsExW u32(wstr,wstr,u32,u32,ptr,ptr,ptr,ptr) implemented
MsiEnumProductsExA u32(str,str,u32,u32,ptr,ptr,ptr,ptr) implemented
MsiEnumRelatedProductsW u32(wstr,u32,u32,ptr) @205 implemented
MsiEnumRelatedProductsA u32(str,u32,u32,ptr) @204 implemented
MsiGetProductCodeW u32(wstr,ptr) @66 implemented
MsiGetProductCodeA u32(str,ptr) @65 implemented
MsiEnumFeaturesW u32(wstr,u32,ptr,ptr) @43 implemented
MsiEnumFeaturesA u32(str,u32,ptr,ptr) @42 implemented
MsiQueryFeatureStateW i32(wstr,wstr) @111 implemented
MsiQueryFeatureStateA i32(str,str) @110 implemented
MsiQueryFeatureStateExW u32(wstr,wstr,u32,wstr,ptr) implemented
MsiQueryFeatureStateExA u32(str,str,u32,str,ptr) implemented
MsiUseFeatureW u32(wstr,wstr) @155 partial
MsiUseFeatureA u32(str,str) @154 partial
MsiUseFeatureExW u32(wstr,wstr,u32,u32) partial
MsiUseFeatureExA u32(str,str,u32,u32) partial
MsiGetFeatureUsageW u32(wstr,wstr,ptr,ptr) @60 partial
MsiGetFeatureUsageA u32(str,str,ptr,ptr) @59 partial
MsiEnumComponentsW u32(u32,ptr) @41 implemented
MsiEnumComponentsA u32(u32,ptr) @40 implemented
MsiEnumClientsW u32(wstr,u32,ptr) @37 implemented
MsiEnumClientsA u32(str,u32,ptr) @36 implemented
MsiGetComponentPathW u32(ptr,wstr,ptr,ptr) @173 implemented
MsiGetComponentPathA u32(ptr,str,ptr,ptr) @172 implemented
MsiGetComponentPathExW u32(ptr,wstr,wstr,u32,ptr,ptr) implemented
MsiGetComponentPathExA u32(ptr,str,str,u32,ptr,ptr) implemented
MsiLocateComponentW u32(wstr,ptr,ptr) @90 implemented
MsiLocateComponentA u32(str,ptr,ptr) @89 implemented
MsiProvideComponentW u32(ptr,wstr,wstr,u32,ptr,ptr) @107 partial
MsiProvideComponentA u32(ptr,str,str,u32,ptr,ptr) @104 partial
MsiProvideQualifiedComponentW u32(wstr,wstr,u32,ptr,ptr) @109 partial
MsiProvideQualifiedComponentA u32(str,str,u32,ptr,ptr) @108 partial
MsiEnumComponentQualifiersW u32(wstr,u32,ptr,ptr,ptr,ptr) @39 partial
MsiEnumComponentQualifiersA u32(str,u32,ptr,ptr,ptr,ptr) @38 partial
MsiEnumPatchesW u32(wstr,u32,ptr,ptr,ptr) @181 partial
MsiEnumPatchesA u32(str,u32,ptr,ptr,ptr) @180 partial
MsiEnumPatchesExW u32(wstr,wstr,u32,u32,u32,ptr,ptr,ptr,ptr,ptr) partial
MsiEnumPatchesExA u32(str,str,u32,u32,u32,ptr,ptr,ptr,ptr,ptr) partial
MsiGetPatchInfoW u32(wstr,wstr,ptr,ptr) @179 partial
MsiGetPatchInfoA u32(str,str,ptr,ptr) @178 partial
MsiGetPatchInfoExW u32(wstr,wstr,wstr,u32,wstr,ptr,ptr) partial
MsiGetPatchInfoExA u32(str,str,str,u32,str,ptr,ptr) partial
MsiIsProductElevatedW u32(wstr,ptr) @215 implemented
MsiIsProductElevatedA u32(str,ptr) @214 implemented
MsiGetShortcutTargetW u32(wstr,ptr,ptr,ptr) @217 partial
MsiGetShortcutTargetA u32(str,ptr,ptr,ptr) @216 partial
MsiGetUserInfoW u32(wstr,ptr,ptr,ptr,ptr,ptr,ptr) @82 implemented
MsiGetUserInfoA u32(str,ptr,ptr,ptr,ptr,ptr,ptr) @81 implemented
MsiCollectUserInfoW u32(wstr) @10 partial
MsiCollectUserInfoA u32(str) @9 partial
MsiGetFileVersionW u32(wstr,ptr,ptr,ptr,ptr) @195 implemented
MsiGetFileVersionA u32(str,ptr,ptr,ptr,ptr) @194 implemented
MsiGetFileHashW u32(wstr,u32,ptr) @219 implemented
MsiGetFileHashA u32(str,u32,ptr) @218 implemented
MsiVerifyPackageW u32(wstr) @157 implemented
MsiVerifyPackageA u32(str) @156 implemented
MsiSourceListGetInfoW u32(wstr,wstr,u32,u32,wstr,ptr,ptr) partial
MsiSourceListGetInfoA u32(str,str,u32,u32,str,ptr,ptr) partial
MsiSourceListSetInfoW u32(wstr,wstr,u32,u32,wstr,wstr) partial
MsiSourceListSetInfoA u32(str,str,u32,u32,str,str) partial
MsiSourceListAddSourceW u32(wstr,wstr,u32,wstr) partial
MsiSourceListAddSourceA u32(str,str,u32,str) partial
MsiSourceListAddSourceExW u32(wstr,wstr,u32,u32,wstr,u32) partial
MsiSourceListAddSourceExA u32(str,str,u32,u32,str,u32) partial
MsiSourceListAddMediaDiskW u32(wstr,wstr,u32,u32,u32,wstr,wstr) partial
MsiSourceListAddMediaDiskA u32(str,str,u32,u32,u32,str,str) partial
MsiSourceListClearAllW u32(wstr,wstr,u32) partial
MsiSourceListClearAllA u32(str,str,u32) partial
MsiSourceListForceResolutionW u32(wstr,wstr,u32) partial
MsiSourceListForceResolutionA u32(str,str,u32) partial
MsiSourceListEnumSourcesW u32(wstr,wstr,u32,u32,u32,ptr,ptr) partial
MsiSourceListEnumSourcesA u32(str,str,u32,u32,u32,ptr,ptr) partial

module msi_main msi
MsiInstallProductW u32(wstr,wstr) @88 implemented
MsiInstallProductA u32(str,str) @87 implemented
MsiConfigureProductW u32(wstr,u32,u32) @16 implemented
MsiConfigureProductA u32(str,u32,u32) @15 implemented
MsiConfigureProductExW u32(wstr,u32,u32,wstr) @190 implemented
MsiConfigureProductExA u32(str,u32,u32,str) @189 implemented
MsiConfigureFeatureW u32(wstr,wstr,u32) @14 implemented
MsiConfigureFeatureA u32(str,str,u32) @11 implemented
MsiReinstallProductW u32(wstr,u32) @131 implemented
MsiReinstallProductA u32(str,u32) @130 implemented
MsiReinstallFeatureW u32(wstr,wstr,u32) @129 implemented
MsiReinstallFeatureA u32(str,str,u32) @126 implemented
MsiSetInternalUI u32(u32,ptr) @141 implemented
MsiSetExternalUIW ptr(ptr,u32,ptr) @137 implemented
MsiSetExternalUIA ptr(ptr,u32,ptr) @136 implemented
MsiSetExternalUIRecord u32(ptr,u32,ptr,ptr) implemented
MsiEnableLogW u32(u32,wstr,u32) @169 implemented
MsiEnableLogA u32(u32,str,u32) @168 implemented
MsiBeginTransactionW u32(wstr,u32,ptr,ptr) partial
MsiBeginTransactionA u32(str,u32,ptr,ptr) partial
MsiEndTransaction u32(u32) partial
MsiJoinTransaction u32(u32,u32,ptr) partial
MsiApplyPatchW u32(wstr,wstr,u32,wstr) @175 implemented
MsiApplyPatchA u32(str,str,u32,str) @174 implemented
MsiApplyMultiplePatchesW u32(wstr,wstr,wstr) partial
MsiApplyMultiplePatchesA u32(str,str,str) partial
MsiRemovePatchesW u32(wstr,wstr,u32,wstr) @238 partial
MsiRemovePatchesA u32(str,str,u32,str) @237 partial
MsiDetermineApplicablePatchesW u32(wstr,u32,ptr) partial
MsiDetermineApplicablePatchesA u32(str,u32,ptr) partial
MsiDeterminePatchSequenceW u32(wstr,wstr,u32,u32,ptr) partial
MsiDeterminePatchSequenceA u32(str,str,u32,u32,ptr) partial
MsiExtractPatchXMLDataW u32(wstr,u32,ptr,ptr) partial
MsiExtractPatchXMLDataA u32(str,u32,ptr,ptr) partial

# The installer's own, behind its dialogs.
module msi_ui msi
MastMsiDialogProc i64(handle,u32,u64,i64) implemented
