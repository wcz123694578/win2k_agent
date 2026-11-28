#ifndef AGENT_MFC_RESOURCE_H
#define AGENT_MFC_RESOURCE_H

#define IDR_MAIN_ACCEL              101
#define IDI_TOOL_NEW                110
#define IDI_TOOL_FOLDER             111
#define IDI_TOOL_COMPACT            112
#define IDI_TOOL_SETTINGS           113

/* Menu & Toolbar Commands */
#define ID_CMD_NEW_SESSION          40001
#define ID_CMD_OPEN_WORKSPACE       40002
#define ID_CMD_SAVE_SESSION         40003
#define ID_CMD_EXIT_APP             40004

#define ID_CMD_COPY_LAST_REPLY      40010
#define ID_CMD_CLEAR_INPUT          40011

#define ID_CMD_TOGGLE_SIDEBAR       40020
#define ID_CMD_COMPACT_CONTEXT      40021
#define ID_CMD_SETTINGS             40022
#define ID_CMD_ABOUT                40023

#define ID_CMD_SEND_OR_STOP         40030
#define ID_CMD_STOP_TURN            40031
#define ID_CMD_AT_FILE_BTN          40032
#define ID_CMD_APPROVE_YES          40033
#define ID_CMD_APPROVE_ALWAYS       40034
#define ID_CMD_APPROVE_NO           40035

#define ID_CMD_PERM_READONLY        40040
#define ID_CMD_PERM_ASK_WRITE       40041
#define ID_CMD_PERM_ASK_ALL         40042
#define ID_CMD_PERM_AUTO            40043

#define ID_CMD_TRAY_RESTORE         40050
#define ID_CMD_TRAY_EXIT            40051

#define ID_CMD_PROFILE_BASE         40100 /* 40100 .. 40149 */
#define ID_CMD_SESSION_DELETE       40200

/* Child Control IDs */
#define IDC_CHAT_VIEWPORT           1001
#define IDC_INPUT_EDIT              1002

/* Settings Dialog Control IDs */
#define IDC_SET_PROFILE_COMBO       1101
#define IDC_SET_NEW_PROFILE_BTN     1102
#define IDC_SET_API_URL_EDIT        1103
#define IDC_SET_API_KEY_EDIT        1104
#define IDC_SET_MODEL_EDIT          1105
#define IDC_SET_PROXY_EDIT          1106
#define IDC_SET_TLS_VERIFY_CHK      1107
#define IDC_SET_TEST_CONN_BTN       1108

/* Timer IDs */
#define IDT_LCD_PULSE               1
#define IDT_TRAY_ANIM               2
#define IDT_SMOKE_DRIVER            3
#define IDT_VIEWPORT_FLUSH          4

/* Custom Window Messages */
#define WM_AGENT_EVENT              (WM_USER + 201)
#define WM_AGENT_APPROVAL_REQ       (WM_USER + 202)
#define WM_TRAY_ICON_NOTIFY         (WM_USER + 203)
#define WM_SETTINGS_TEST_RESULT     (WM_USER + 204)

#endif /* AGENT_MFC_RESOURCE_H */
