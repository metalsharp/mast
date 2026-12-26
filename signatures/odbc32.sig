# odbc32.dll: the Driver Manager of ODBC without a driver, as on a Windows that has none: a connection finds no data source, and so no
# statement ever is. Its numbers are those that SQLGetFunctions has for the functions of ODBC 1 and 2, and 100 more for the wide form.
dll odbc32.dll 0x191C00000

module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlallocconnect-function
SQLAllocConnect i16(handle,ptr) @1 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlallocenv-function
SQLAllocEnv i16(ptr) @2 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlallocstmt-function
SQLAllocStmt i16(handle,ptr) @3 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlconnect-function
SQLConnect i16(handle,ptr,i16,ptr,i16,ptr,i16) @7 implemented
SQLConnectW i16(handle,ptr,i16,ptr,i16,ptr,i16) @107 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqldisconnect-function
SQLDisconnect i16(handle) @9 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlerror-function
SQLError i16(handle,handle,handle,ptr,ptr,ptr,i16,ptr) @10 implemented
SQLErrorW i16(handle,handle,handle,ptr,ptr,ptr,i16,ptr) @110 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlfreeconnect-function
SQLFreeConnect i16(handle) @14 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlfreeenv-function
SQLFreeEnv i16(handle) @15 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlallochandle-function
SQLAllocHandle i16(i16,handle,ptr) @24 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlfreehandle-function
SQLFreeHandle i16(i16,handle) @31 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlgetdiagrec-function
SQLGetDiagRec i16(i16,handle,i16,ptr,ptr,ptr,i16,ptr) @36 implemented
SQLGetDiagRecW i16(i16,handle,i16,ptr,ptr,ptr,i16,ptr) @136 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlgetenvattr-function
SQLGetEnvAttr i16(handle,i32,ptr,i32,ptr) @37 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlsetconnectattr-function
SQLSetConnectAttr i16(handle,i32,ptr,i32) @39 partial
SQLSetConnectAttrW i16(handle,i32,ptr,i32) @139 partial
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqldriverconnect-function
SQLDriverConnect i16(handle,handle,ptr,i16,ptr,i16,ptr,u16) @41 implemented
SQLDriverConnectW i16(handle,handle,ptr,i16,ptr,i16,ptr,u16) @141 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlgetinfo-function
SQLGetInfo i16(handle,u16,ptr,i16,ptr) @45 implemented
SQLGetInfoW i16(handle,u16,ptr,i16,ptr) @145 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlbrowseconnect-function
SQLBrowseConnect i16(handle,ptr,i16,ptr,i16,ptr) @55 implemented
SQLBrowseConnectW i16(handle,ptr,i16,ptr,i16,ptr) @155 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqldatasources-function
SQLDataSources i16(handle,u16,ptr,i16,ptr,ptr,i16,ptr) @57 implemented
SQLDataSourcesW i16(handle,u16,ptr,i16,ptr,ptr,i16,ptr) @157 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqldrivers-function
SQLDrivers i16(handle,u16,ptr,i16,ptr,ptr,i16,ptr) @71 implemented
SQLDriversW i16(handle,u16,ptr,i16,ptr,ptr,i16,ptr) @171 implemented
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlsetenvattr-function
SQLSetEnvAttr i16(handle,i32,ptr,i32) @75 partial

# A statement's: SQL_INVALID_HANDLE.
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlbindcol-function
SQLBindCol i16(handle,u16,i16,ptr,i64,ptr) @4 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlcancel-function
SQLCancel i16(handle) @5 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqldescribecol-function
SQLDescribeCol i16(handle,u16,ptr,i16,ptr,ptr,ptr,ptr,ptr) @8 stub 0xFFFE -
SQLDescribeColW i16(handle,u16,ptr,i16,ptr,ptr,ptr,ptr,ptr) @108 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlexecdirect-function
SQLExecDirect i16(handle,ptr,i32) @11 stub 0xFFFE -
SQLExecDirectW i16(handle,ptr,i32) @111 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlexecute-function
SQLExecute i16(handle) @12 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlfetch-function
SQLFetch i16(handle) @13 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlfreestmt-function
SQLFreeStmt i16(handle,u16) @16 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlnumresultcols-function
SQLNumResultCols i16(handle,ptr) @18 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlprepare-function
SQLPrepare i16(handle,ptr,i32) @19 stub 0xFFFE -
SQLPrepareW i16(handle,ptr,i32) @119 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlrowcount-function
SQLRowCount i16(handle,ptr) @20 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlclosecursor-function
SQLCloseCursor i16(handle) @26 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlcolattribute-function
SQLColAttribute i16(handle,u16,u16,ptr,i16,ptr,ptr) @27 stub 0xFFFE -
SQLColAttributeW i16(handle,u16,u16,ptr,i16,ptr,ptr) @127 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlendtran-function
SQLEndTran i16(i16,handle,i16) @29 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlfetchscroll-function
SQLFetchScroll i16(handle,i16,i64) @30 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlgetstmtattr-function
SQLGetStmtAttr i16(handle,i32,ptr,i32,ptr) @38 stub 0xFFFE -
SQLGetStmtAttrW i16(handle,i32,ptr,i32,ptr) @138 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlcolumns-function
SQLColumns i16(handle,ptr,i16,ptr,i16,ptr,i16,ptr,i16) @40 stub 0xFFFE -
SQLColumnsW i16(handle,ptr,i16,ptr,i16,ptr,i16,ptr,i16) @140 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlgetdata-function
SQLGetData i16(handle,u16,i16,ptr,i64,ptr) @43 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqltables-function
SQLTables i16(handle,ptr,i16,ptr,i16,ptr,i16,ptr,i16) @54 stub 0xFFFE -
SQLTablesW i16(handle,ptr,i16,ptr,i16,ptr,i16,ptr,i16) @154 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlmoreresults-function
SQLMoreResults i16(handle) @61 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlbindparameter-function
SQLBindParameter i16(handle,u16,i16,i16,i16,u64,i16,ptr,i64,ptr) @72 stub 0xFFFE -
module odbc https://learn.microsoft.com/en-us/sql/odbc/reference/syntax/sqlsetstmtattr-function
SQLSetStmtAttr i16(handle,i32,ptr,i32) @76 stub 0xFFFE -
SQLSetStmtAttrW i16(handle,i32,ptr,i32) @176 stub 0xFFFE -

# The functions with a wide form have their narrow one with an A too.
SQLConnectA = odbc32.SQLConnect
SQLErrorA = odbc32.SQLError
SQLGetDiagRecA = odbc32.SQLGetDiagRec
SQLSetConnectAttrA = odbc32.SQLSetConnectAttr
SQLDriverConnectA = odbc32.SQLDriverConnect
SQLGetInfoA = odbc32.SQLGetInfo
SQLBrowseConnectA = odbc32.SQLBrowseConnect
SQLDataSourcesA = odbc32.SQLDataSources
SQLDriversA = odbc32.SQLDrivers
SQLDescribeColA = odbc32.SQLDescribeCol
SQLExecDirectA = odbc32.SQLExecDirect
SQLPrepareA = odbc32.SQLPrepare
SQLColAttributeA = odbc32.SQLColAttribute
SQLGetStmtAttrA = odbc32.SQLGetStmtAttr
SQLColumnsA = odbc32.SQLColumns
SQLTablesA = odbc32.SQLTables
SQLSetStmtAttrA = odbc32.SQLSetStmtAttr
