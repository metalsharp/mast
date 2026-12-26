// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// ODBC's Driver Manager as on a Windows without a driver: handles, their errors, and a connection that finds no data source.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <sql.h>
#include <sqlext.h>

static int wrong, checks;
#define CHECK(c) do { checks++; if (!(c)) { wrong++; printf("  not ok, line %d: %s\n", __LINE__, #c); } } while (0)

int main(void) {
    SQLHENV env = NULL;
    SQLHDBC dbc = (SQLHDBC)5;
    SQLHSTMT stmt = (SQLHSTMT)5;
    SQLCHAR state[6], text[200], small[9];
    SQLWCHAR wide_state[6], wide[200];
    SQLINTEGER native = 5, version = 0;
    SQLSMALLINT n = 0, m = 0;
    CHECK(SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &env) == SQL_SUCCESS && env);
    // Without a version there is no connection.
    CHECK(SQLAllocHandle(SQL_HANDLE_DBC, env, &dbc) == SQL_ERROR && !dbc);
    CHECK(SQLGetDiagRecA(SQL_HANDLE_ENV, env, 1, state, &native, text, sizeof text, &n) == SQL_SUCCESS && !strcmp((char *)state, "HY010") && n == (int)strlen((char *)text));
    CHECK(SQLSetEnvAttr(env, SQL_ATTR_ODBC_VERSION, (SQLPOINTER)7, 0) == SQL_ERROR);
    CHECK(SQLSetEnvAttr(env, SQL_ATTR_ODBC_VERSION, (SQLPOINTER)SQL_OV_ODBC3, 0) == SQL_SUCCESS);
    CHECK(SQLGetEnvAttr(env, SQL_ATTR_ODBC_VERSION, &version, 0, NULL) == SQL_SUCCESS && version == 3);
    CHECK(SQLGetDiagRecA(SQL_HANDLE_ENV, env, 1, state, &native, text, sizeof text, &n) == SQL_NO_DATA);
    CHECK(SQLDriversA(env, SQL_FETCH_FIRST, text, sizeof text, &n, NULL, 0, &m) == SQL_NO_DATA);
    CHECK(SQLDataSourcesA(env, SQL_FETCH_FIRST, text, sizeof text, &n, text, sizeof text, &m) == SQL_NO_DATA);
    CHECK(SQLAllocHandle(SQL_HANDLE_DBC, env, &dbc) == SQL_SUCCESS && dbc);
    CHECK(SQLSetConnectAttrA(dbc, SQL_ATTR_LOGIN_TIMEOUT, (SQLPOINTER)5, 0) == SQL_SUCCESS);
    CHECK(SQLDriverConnectA(dbc, NULL, (SQLCHAR *)"DRIVER={SQL Server};SERVER=none", SQL_NTS, text, sizeof text, &n, SQL_DRIVER_NOPROMPT) == SQL_ERROR);
    CHECK(SQLGetDiagRecA(SQL_HANDLE_DBC, dbc, 1, state, &native, text, sizeof text, &n) == SQL_SUCCESS && !strcmp((char *)state, "IM002") && native == 0);
    CHECK(SQLGetDiagRecA(SQL_HANDLE_DBC, dbc, 1, state, &native, small, sizeof small, &m) == SQL_SUCCESS_WITH_INFO && m == n && strlen((char *)small) == 8);
    CHECK(SQLGetDiagRecA(SQL_HANDLE_DBC, dbc, 2, state, &native, text, sizeof text, &n) == SQL_NO_DATA);
    CHECK(SQLGetDiagRecA(SQL_HANDLE_DBC, dbc, 0, state, &native, text, sizeof text, &n) == SQL_ERROR);
    CHECK(SQLGetDiagRecW(SQL_HANDLE_DBC, dbc, 1, wide_state, &native, wide, 200, &n) == SQL_SUCCESS && !wcscmp(wide_state, L"IM002") && n == (int)wcslen(wide) && wcsstr(wide, L"Data source name"));
    CHECK(SQLGetDiagRecA(SQL_HANDLE_ENV, dbc, 1, state, &native, text, sizeof text, &n) == SQL_INVALID_HANDLE);
    CHECK(SQLAllocHandle(SQL_HANDLE_STMT, dbc, &stmt) == SQL_ERROR && !stmt);
    CHECK(SQLExecDirectA(stmt, (SQLCHAR *)"SELECT 1", SQL_NTS) == SQL_INVALID_HANDLE);
    CHECK(SQLFreeHandle(SQL_HANDLE_ENV, env) == SQL_ERROR);
    CHECK(SQLFreeHandle(SQL_HANDLE_DBC, dbc) == SQL_SUCCESS);
    CHECK(SQLFreeHandle(SQL_HANDLE_ENV, env) == SQL_SUCCESS);
    CHECK(SQLFreeHandle(SQL_HANDLE_ENV, NULL) == SQL_INVALID_HANDLE);
    // By number, as InstallShield's helper imports them, and ODBC 2's way.
    HMODULE dll = GetModuleHandleA("odbc32.dll");
    CHECK(GetProcAddress(dll, MAKEINTRESOURCEA(24)) == GetProcAddress(dll, "SQLAllocHandle"));
    CHECK(GetProcAddress(dll, MAKEINTRESOURCEA(41)) == GetProcAddress(dll, "SQLDriverConnect"));
    SQLRETURN (SQL_API *old)(SQLHENV *) = (void *)GetProcAddress(dll, MAKEINTRESOURCEA(2));
    SQLRETURN (SQL_API *last)(SQLHENV, SQLHDBC, SQLHSTMT, SQLCHAR *, SQLINTEGER *, SQLCHAR *, SQLSMALLINT, SQLSMALLINT *) = (void *)GetProcAddress(dll, MAKEINTRESOURCEA(10));
    CHECK(old && last && old(&env) == SQL_SUCCESS && SQLAllocHandle(SQL_HANDLE_DBC, env, &dbc) == SQL_SUCCESS);
    CHECK(SQLConnectA(dbc, (SQLCHAR *)"none", SQL_NTS, NULL, 0, NULL, 0) == SQL_ERROR);
    CHECK(last(env, dbc, NULL, state, &native, text, sizeof text, &n) == SQL_SUCCESS && !strcmp((char *)state, "IM002"));
    CHECK(last(env, dbc, NULL, state, &native, text, sizeof text, &n) == SQL_NO_DATA);
    printf("odbc: %d checks, %d wrong\n", checks, wrong);
    return wrong != 0;
}
