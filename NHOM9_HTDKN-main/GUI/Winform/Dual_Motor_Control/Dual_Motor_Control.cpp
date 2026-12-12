#include "pch.h"
#include "framework.h"
#include "Dual_Motor_Control.h"
#include "Dual_Motor_ControlDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CDualMotorControlApp, CWinApp)
    ON_COMMAND(ID_HELP, &CWinApp::OnHelp)
END_MESSAGE_MAP()

CDualMotorControlApp::CDualMotorControlApp()
{
}

CDualMotorControlApp theApp;

BOOL CDualMotorControlApp::InitInstance()
{
    CWinApp::InitInstance();

    CDualMotorControlDlg dlg;
    m_pMainWnd = &dlg;
    dlg.DoModal();

    return FALSE;
}
