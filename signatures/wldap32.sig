# wldap32.dll: LDAP, for which there is no client: no directory can be reached. Programs that carry an HTTP library import it, by
# numbers that no page of Microsoft's lists. Each of those that programs were seen to import gives 0, which is no session of the functions
# that make one, and without a session they call no other.
dll wldap32.dll 0x18F000000

module urls winldap
LdapGetLastError u32() implemented
LdapMapErrorToWin32 u32(u32) implemented
ldap_init ptr(ptr,u32) stub 0 8250
ldap_initW ptr(ptr,u32) stub 0 8250
ldap_initA ptr(ptr,u32) stub 0 8250
ldap_open ptr(ptr,u32) stub 0 8250
ldap_openW ptr(ptr,u32) stub 0 8250
ldap_openA ptr(ptr,u32) stub 0 8250
cldap_open ptr(ptr,u32) stub 0 8250
cldap_openW ptr(ptr,u32) stub 0 8250
cldap_openA ptr(ptr,u32) stub 0 8250
ldap_sslinit ptr(ptr,u32,i32) stub 0 8250
ldap_sslinitW ptr(ptr,u32,i32) stub 0 8250
ldap_sslinitA ptr(ptr,u32,i32) stub 0 8250
ldap_simple_bind u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_simple_bindW u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_simple_bindA u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_simple_bind_s u32(ptr,ptr,ptr) stub 0x51 -
ldap_simple_bind_sW u32(ptr,ptr,ptr) stub 0x51 -
ldap_simple_bind_sA u32(ptr,ptr,ptr) stub 0x51 -
ldap_bind u32(ptr,ptr,ptr,u32) stub 0xFFFFFFFF -
ldap_bindW u32(ptr,ptr,ptr,u32) stub 0xFFFFFFFF -
ldap_bindA u32(ptr,ptr,ptr,u32) stub 0xFFFFFFFF -
ldap_bind_s u32(ptr,ptr,ptr,u32) stub 0x51 -
ldap_bind_sW u32(ptr,ptr,ptr,u32) stub 0x51 -
ldap_bind_sA u32(ptr,ptr,ptr,u32) stub 0x51 -
ldap_search u32(ptr,ptr,u32,ptr,ptr,u32) stub 0xFFFFFFFF -
ldap_searchW u32(ptr,ptr,u32,ptr,ptr,u32) stub 0xFFFFFFFF -
ldap_searchA u32(ptr,ptr,u32,ptr,ptr,u32) stub 0xFFFFFFFF -
ldap_search_s u32(ptr,ptr,u32,ptr,ptr,u32,ptr) stub 0x51 -
ldap_search_sW u32(ptr,ptr,u32,ptr,ptr,u32,ptr) stub 0x51 -
ldap_search_sA u32(ptr,ptr,u32,ptr,ptr,u32,ptr) stub 0x51 -
ldap_search_st u32(ptr,ptr,u32,ptr,ptr,u32,ptr,ptr) stub 0x51 -
ldap_search_stW u32(ptr,ptr,u32,ptr,ptr,u32,ptr,ptr) stub 0x51 -
ldap_search_stA u32(ptr,ptr,u32,ptr,ptr,u32,ptr,ptr) stub 0x51 -
ldap_add u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_addW u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_addA u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_add_s u32(ptr,ptr,ptr) stub 0x51 -
ldap_add_sW u32(ptr,ptr,ptr) stub 0x51 -
ldap_add_sA u32(ptr,ptr,ptr) stub 0x51 -
ldap_modify u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_modifyW u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_modifyA u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_modify_s u32(ptr,ptr,ptr) stub 0x51 -
ldap_modify_sW u32(ptr,ptr,ptr) stub 0x51 -
ldap_modify_sA u32(ptr,ptr,ptr) stub 0x51 -
ldap_delete u32(ptr,ptr) stub 0xFFFFFFFF -
ldap_deleteW u32(ptr,ptr) stub 0xFFFFFFFF -
ldap_deleteA u32(ptr,ptr) stub 0xFFFFFFFF -
ldap_delete_s u32(ptr,ptr) stub 0x51 -
ldap_delete_sW u32(ptr,ptr) stub 0x51 -
ldap_delete_sA u32(ptr,ptr) stub 0x51 -
ldap_compare u32(ptr,ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_compareW u32(ptr,ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_compareA u32(ptr,ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_compare_s u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_compare_sW u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_compare_sA u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_modrdn u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_modrdnW u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_modrdnA u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ldap_modrdn_s u32(ptr,ptr,ptr) stub 0x51 -
ldap_modrdn_sW u32(ptr,ptr,ptr) stub 0x51 -
ldap_modrdn_sA u32(ptr,ptr,ptr) stub 0x51 -
ldap_modrdn2 u32(ptr,ptr,ptr,i32) stub 0xFFFFFFFF -
ldap_modrdn2W u32(ptr,ptr,ptr,i32) stub 0xFFFFFFFF -
ldap_modrdn2A u32(ptr,ptr,ptr,i32) stub 0xFFFFFFFF -
ldap_modrdn2_s u32(ptr,ptr,ptr,i32) stub 0x51 -
ldap_modrdn2_sW u32(ptr,ptr,ptr,i32) stub 0x51 -
ldap_modrdn2_sA u32(ptr,ptr,ptr,i32) stub 0x51 -
ldap_search_ext u32(ptr,ptr,u32,ptr,ptr,u32,ptr,ptr,u32,u32,ptr) stub 0x51 -
ldap_search_extW u32(ptr,ptr,u32,ptr,ptr,u32,ptr,ptr,u32,u32,ptr) stub 0x51 -
ldap_search_extA u32(ptr,ptr,u32,ptr,ptr,u32,ptr,ptr,u32,u32,ptr) stub 0x51 -
ldap_search_ext_s u32(ptr,ptr,u32,ptr,ptr,u32,ptr,ptr,ptr,u32,ptr) stub 0x51 -
ldap_search_ext_sW u32(ptr,ptr,u32,ptr,ptr,u32,ptr,ptr,ptr,u32,ptr) stub 0x51 -
ldap_search_ext_sA u32(ptr,ptr,u32,ptr,ptr,u32,ptr,ptr,ptr,u32,ptr) stub 0x51 -
ldap_add_ext u32(ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_add_extW u32(ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_add_extA u32(ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_add_ext_s u32(ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_add_ext_sW u32(ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_add_ext_sA u32(ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_modify_ext u32(ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_modify_extW u32(ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_modify_extA u32(ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_modify_ext_s u32(ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_modify_ext_sW u32(ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_modify_ext_sA u32(ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_delete_ext u32(ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_delete_extW u32(ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_delete_extA u32(ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_delete_ext_s u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_delete_ext_sW u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_delete_ext_sA u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_compare_ext u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_compare_extW u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_compare_extA u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_compare_ext_s u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_compare_ext_sW u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_compare_ext_sA u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_rename_ext u32(ptr,ptr,ptr,ptr,i32,ptr,ptr,ptr) stub 0x51 -
ldap_rename_extW u32(ptr,ptr,ptr,ptr,i32,ptr,ptr,ptr) stub 0x51 -
ldap_rename_extA u32(ptr,ptr,ptr,ptr,i32,ptr,ptr,ptr) stub 0x51 -
ldap_rename_ext_s u32(ptr,ptr,ptr,ptr,i32,ptr,ptr) stub 0x51 -
ldap_rename_ext_sW u32(ptr,ptr,ptr,ptr,i32,ptr,ptr) stub 0x51 -
ldap_rename_ext_sA u32(ptr,ptr,ptr,ptr,i32,ptr,ptr) stub 0x51 -
ldap_get_option u32(ptr,i32,ptr) stub 0x51 -
ldap_get_optionW u32(ptr,i32,ptr) stub 0x51 -
ldap_get_optionA u32(ptr,i32,ptr) stub 0x51 -
ldap_set_option u32(ptr,i32,ptr) stub 0x51 -
ldap_set_optionW u32(ptr,i32,ptr) stub 0x51 -
ldap_set_optionA u32(ptr,i32,ptr) stub 0x51 -
ldap_parse_result u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,u8) stub 0x51 -
ldap_parse_resultW u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,u8) stub 0x51 -
ldap_parse_resultA u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr,u8) stub 0x51 -
ldap_extended_operation u32(ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_extended_operationW u32(ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_extended_operationA u32(ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_check_filterW u32(ptr,ptr) stub 0x51 -
ldap_check_filterA u32(ptr,ptr) stub 0x51 -
ldap_create_page_control u32(ptr,u32,ptr,u8,ptr) stub 0x51 -
ldap_create_page_controlW u32(ptr,u32,ptr,u8,ptr) stub 0x51 -
ldap_create_page_controlA u32(ptr,u32,ptr,u8,ptr) stub 0x51 -
ldap_parse_page_control u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_parse_page_controlW u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_parse_page_controlA u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_create_sort_control u32(ptr,ptr,u8,ptr) stub 0x51 -
ldap_create_sort_controlW u32(ptr,ptr,u8,ptr) stub 0x51 -
ldap_create_sort_controlA u32(ptr,ptr,u8,ptr) stub 0x51 -
ldap_parse_sort_control u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_parse_sort_controlW u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_parse_sort_controlA u32(ptr,ptr,ptr,ptr) stub 0x51 -
ldap_parse_reference u32(ptr,ptr,ptr) stub 0x51 -
ldap_parse_referenceW u32(ptr,ptr,ptr) stub 0x51 -
ldap_parse_referenceA u32(ptr,ptr,ptr) stub 0x51 -
ldap_start_tls_sW u32(ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_start_tls_sA u32(ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_sasl_bindW u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_sasl_bindA u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_sasl_bind_sW u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_sasl_bind_sA u32(ptr,ptr,ptr,ptr,ptr,ptr,ptr) stub 0x51 -
ldap_first_attribute ptr(ptr,ptr,ptr) stub 0 -
ldap_first_attributeW ptr(ptr,ptr,ptr) stub 0 -
ldap_first_attributeA ptr(ptr,ptr,ptr) stub 0 -
ldap_next_attribute ptr(ptr,ptr,ptr) stub 0 -
ldap_next_attributeW ptr(ptr,ptr,ptr) stub 0 -
ldap_next_attributeA ptr(ptr,ptr,ptr) stub 0 -
ldap_get_values ptr(ptr,ptr,ptr) stub 0 -
ldap_get_valuesW ptr(ptr,ptr,ptr) stub 0 -
ldap_get_valuesA ptr(ptr,ptr,ptr) stub 0 -
ldap_get_values_len ptr(ptr,ptr,ptr) stub 0 -
ldap_get_values_lenW ptr(ptr,ptr,ptr) stub 0 -
ldap_get_values_lenA ptr(ptr,ptr,ptr) stub 0 -
ldap_get_dn ptr(ptr,ptr) stub 0 -
ldap_get_dnW ptr(ptr,ptr) stub 0 -
ldap_get_dnA ptr(ptr,ptr) stub 0 -
ldap_dn2ufn ptr(ptr) stub 0 -
ldap_dn2ufnW ptr(ptr) stub 0 -
ldap_dn2ufnA ptr(ptr) stub 0 -
ldap_explode_dn ptr(ptr,u32) stub 0 -
ldap_explode_dnW ptr(ptr,u32) stub 0 -
ldap_explode_dnA ptr(ptr,u32) stub 0 -
ldap_err2string ptr(u32) stub 0 -
ldap_err2stringW ptr(u32) stub 0 -
ldap_err2stringA ptr(u32) stub 0 -
ldap_memfree u32(ptr) stub 0 -
ldap_memfreeW u32(ptr) stub 0 -
ldap_memfreeA u32(ptr) stub 0 -
ldap_control_free u32(ptr) stub 0 -
ldap_control_freeW u32(ptr) stub 0 -
ldap_control_freeA u32(ptr) stub 0 -
ldap_value_free u32(ptr) stub 0 -
ldap_value_freeW u32(ptr) stub 0 -
ldap_value_freeA u32(ptr) stub 0 -
ldap_controls_free u32(ptr) stub 0 -
ldap_controls_freeW u32(ptr) stub 0 -
ldap_controls_freeA u32(ptr) stub 0 -
ldap_free_controls u32(ptr) stub 0 -
ldap_free_controlsW u32(ptr) stub 0 -
ldap_free_controlsA u32(ptr) stub 0 -
ldap_count_values u32(ptr) stub 0 -
ldap_count_valuesW u32(ptr) stub 0 -
ldap_count_valuesA u32(ptr) stub 0 -
ldap_connect u32(ptr,ptr) stub 0x51 -
ldap_unbind u32(ptr) stub 0 -
ldap_unbind_s u32(ptr) stub 0 -
ldap_stop_tls_s u32(ptr) stub 0 -
ldap_startup u32(ptr,ptr) stub 0x51 -
ldap_cleanup u32(handle) stub 0 -
ldap_abandon u32(ptr,u32) stub 0 -
ldap_result u32(ptr,u32,u32,ptr,ptr) stub 0xFFFFFFFF -
ldap_result2error u32(ptr,ptr,u32) stub 0x51 -
ldap_msgfree u32(ptr) stub 0 -
ldap_count_entries u32(ptr,ptr) stub 0 -
ldap_count_references u32(ptr,ptr) stub 0 -
ldap_count_values_len u32(ptr) stub 0 -
ldap_value_free_len u32(ptr) stub 0 -
ldap_perror u32(ptr,ptr) stub 0 -
ldap_set_dbg_flags u32(u32) stub 0 -
ldap_set_dbg_routine u32(ptr) stub 0 -
ldap_close_extended_op u32(ptr,u32) stub 0x51 -
ldap_first_entry ptr(ptr,ptr) stub 0 -
ldap_next_entry ptr(ptr,ptr) stub 0 -
ldap_first_reference ptr(ptr,ptr) stub 0 -
ldap_next_reference ptr(ptr,ptr) stub 0 -
ldap_conn_from_msg ptr(ptr,ptr) stub 0 -
ber_init ptr(ptr) stub 0 -
ber_alloc_t ptr(i32) stub 0 -
ber_bvdup ptr(ptr) stub 0 -
ber_free u32(ptr,i32) stub 0 -
ber_bvfree u32(ptr) stub 0 -
ber_bvecfree u32(ptr) stub 0 -
ber_flatten u32(ptr,ptr) stub 0xFFFFFFFF -
ber_peek_tag u32(ptr,ptr) stub 0xFFFFFFFF -
ber_skip_tag u32(ptr,ptr) stub 0xFFFFFFFF -
ber_first_element u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ber_next_element u32(ptr,ptr,ptr) stub 0xFFFFFFFF -
ber_printf u32(ptr,ptr) stub 0xFFFFFFFF -
ber_scanf u32(ptr,ptr) stub 0xFFFFFFFF -
MastLdap14 ptr(ptr) @14 stub 0 8250 -
MastLdap22 ptr(ptr) @22 stub 0 8250 -
MastLdap26 ptr(ptr) @26 stub 0 8250 -
MastLdap27 ptr(ptr) @27 stub 0 8250 -
MastLdap30 ptr(ptr) @30 stub 0 8250 -
MastLdap32 ptr(ptr) @32 stub 0 8250 -
MastLdap33 ptr(ptr) @33 stub 0 8250 -
MastLdap35 ptr(ptr) @35 stub 0 8250 -
MastLdap41 ptr(ptr) @41 stub 0 8250 -
MastLdap45 ptr(ptr) @45 stub 0 8250 -
MastLdap46 ptr(ptr) @46 stub 0 8250 -
MastLdap50 ptr(ptr) @50 stub 0 8250 -
MastLdap60 ptr(ptr) @60 stub 0 8250 -
MastLdap79 ptr(ptr) @79 stub 0 8250 -
MastLdap118 ptr(ptr) @118 stub 0 8250 -
MastLdap127 ptr(ptr) @127 stub 0 8250 -
MastLdap133 ptr(ptr) @133 stub 0 8250 -
MastLdap142 ptr(ptr) @142 stub 0 8250 -
MastLdap143 ptr(ptr) @143 stub 0 8250 -
MastLdap145 ptr(ptr) @145 stub 0 8250 -
MastLdap147 ptr(ptr) @147 stub 0 8250 -
MastLdap167 ptr(ptr) @167 stub 0 8250 -
MastLdap200 ptr(ptr) @200 stub 0 8250 -
MastLdap208 ptr(ptr) @208 stub 0 8250 -
MastLdap211 ptr(ptr) @211 stub 0 8250 -
MastLdap216 ptr(ptr) @216 stub 0 8250 -
MastLdap217 ptr(ptr) @217 stub 0 8250 -
MastLdap219 ptr(ptr) @219 stub 0 8250 -
MastLdap301 ptr(ptr) @301 stub 0 8250 -
