#include "pch.h"
#include "framework.h"
#include "Dual_Motor_Control.h"
#include "Dual_Motor_ControlDlg.h"
#include "afxdialogex.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

//  About Dialog
class CAboutDlg : public CDialogEx
{
public:
    CAboutDlg() : CDialogEx(IDD_ABOUTBOX) {}
    enum { IDD = IDD_ABOUTBOX };
protected:
    virtual void DoDataExchange(CDataExchange* pDX) { CDialogEx::DoDataExchange(pDX); }
    DECLARE_MESSAGE_MAP()
};

BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
END_MESSAGE_MAP()

//  Main Dialog
CDualMotorControlDlg::CDualMotorControlDlg(CWnd* pParent /*=nullptr*/)
    : CDialogEx(IDD_DUAL_MOTOR_CONTROL_DIALOG, pParent)
{
    m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
    m_m1.motorId = 1;
    m_m2.motorId = 2;
    m_nLastSentMotorId = 1;
}

CDualMotorControlDlg::~CDualMotorControlDlg()
{
    if (IsOpen()) {
        ClosePort(FALSE);
    }
}

void CDualMotorControlDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);

    // Serial
    DDX_Control(pDX, IDC_COMBO_SERIALNAME, m_comboSerialName);
    DDX_Control(pDX, IDC_COMBO_SERIALBAUD, m_comboSerialBaud);
    DDX_Control(pDX, IDC_BUTTON_OPEN,     m_btnOpen);
    DDX_Control(pDX, IDC_STATIC_PORT_STATUS, m_staticPortStatus);

    // Receive
    DDX_Control(pDX, IDC_LIST_RECEIVE,     m_editReceive);

    // Motor 1
    DDX_Control(pDX, IDC_EDIT_M1_KP,       m_editM1Kp);
    DDX_Control(pDX, IDC_EDIT_M1_KI,       m_editM1Ki);
    DDX_Control(pDX, IDC_EDIT_M1_KD,       m_editM1Kd);
    DDX_Control(pDX, IDC_STATIC_M1_PID_STATUS, m_staticM1PidStatus);

    DDX_Control(pDX, IDC_EDIT_M1_VEL,      m_editM1Vel);
    DDX_Control(pDX, IDC_STATIC_M1_RMS,    m_staticM1Rms);
    DDX_Control(pDX, IDC_STATIC_M1_OP_STATUS, m_staticM1OpStatus);

    // Motor 2
    DDX_Control(pDX, IDC_EDIT_M2_KP,       m_editM2Kp);
    DDX_Control(pDX, IDC_EDIT_M2_KI,       m_editM2Ki);
    DDX_Control(pDX, IDC_EDIT_M2_KD,       m_editM2Kd);
    DDX_Control(pDX, IDC_STATIC_M2_PID_STATUS, m_staticM2PidStatus);

    DDX_Control(pDX, IDC_EDIT_M2_VEL,      m_editM2Vel);
    DDX_Control(pDX, IDC_STATIC_M2_RMS,    m_staticM2Rms);
    DDX_Control(pDX, IDC_STATIC_M2_OP_STATUS, m_staticM2OpStatus);

    // Graphs
    DDX_Control(pDX, IDC_PIC_M1_VEL_GRAPH, m_picM1VelGraph);
    DDX_Control(pDX, IDC_PIC_M2_VEL_GRAPH, m_picM2VelGraph);
}

BEGIN_MESSAGE_MAP(CDualMotorControlDlg, CDialogEx)
    ON_WM_SYSCOMMAND()
    ON_WM_PAINT()
    ON_WM_QUERYDRAGICON()
    ON_WM_DEVICECHANGE()
    ON_WM_TIMER()
    ON_MESSAGE(WM_USER_UART_RX, &CDualMotorControlDlg::OnUartRxMessage)
    ON_MESSAGE(WM_USER_UART_STATUS, &CDualMotorControlDlg::OnUartStatusMessage)

    // Serial
    ON_BN_CLICKED(IDC_BUTTON_OPEN,        &CDualMotorControlDlg::OnBnClickedButtonOpen)

    // Motor 1
    ON_BN_CLICKED(IDC_BUTTON_M1_SEND,     &CDualMotorControlDlg::OnBnClickedButtonM1Send)
    ON_BN_CLICKED(IDC_BUTTON_M1_TUNING,   &CDualMotorControlDlg::OnBnClickedButtonM1Tuning)
    ON_BN_CLICKED(IDC_BUTTON_M1_GET_PID,  &CDualMotorControlDlg::OnBnClickedButtonM1GetPid)
    ON_BN_CLICKED(IDC_BUTTON_M1_SENDVEL,  &CDualMotorControlDlg::OnBnClickedButtonM1Sendvel)
    ON_BN_CLICKED(IDC_BUTTON_M1_RUN,      &CDualMotorControlDlg::OnBnClickedButtonM1Run)
    ON_BN_CLICKED(IDC_BUTTON_M1_GET_RMS,  &CDualMotorControlDlg::OnBnClickedButtonM1GetRms)

    // Motor 2
    ON_BN_CLICKED(IDC_BUTTON_M2_SEND,     &CDualMotorControlDlg::OnBnClickedButtonM2Send)
    ON_BN_CLICKED(IDC_BUTTON_M2_TUNING,   &CDualMotorControlDlg::OnBnClickedButtonM2Tuning)
    ON_BN_CLICKED(IDC_BUTTON_M2_GET_PID,  &CDualMotorControlDlg::OnBnClickedButtonM2GetPid)
    ON_BN_CLICKED(IDC_BUTTON_M2_SENDVEL,  &CDualMotorControlDlg::OnBnClickedButtonM2Sendvel)
    ON_BN_CLICKED(IDC_BUTTON_M2_RUN,      &CDualMotorControlDlg::OnBnClickedButtonM2Run)
    ON_BN_CLICKED(IDC_BUTTON_M2_GET_RMS,  &CDualMotorControlDlg::OnBnClickedButtonM2GetRms)
END_MESSAGE_MAP()

//  OnInitDialog
 BOOL CDualMotorControlDlg::OnInitDialog()
{
    CDialogEx::OnInitDialog();

    ASSERT((IDM_ABOUTBOX & 0xFFF0) == IDM_ABOUTBOX);
    ASSERT(IDM_ABOUTBOX < 0xF000);
    CMenu* pSysMenu = GetSystemMenu(FALSE);
    if (pSysMenu) {
        CString strAboutMenu;
        strAboutMenu.LoadString(IDS_ABOUTBOX);
        if (!strAboutMenu.IsEmpty()) {
            pSysMenu->AppendMenu(MF_SEPARATOR);
            pSysMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, strAboutMenu);
        }
    }

    SetIcon(m_hIcon, TRUE);
    SetIcon(m_hIcon, FALSE);

    // Monospace font for log monitor
    m_fontLog.CreatePointFont(85, _T("Consolas"));
    m_editReceive.SetFont(&m_fontLog);

    // Baudrates
    m_comboSerialBaud.AddString(_T("9600"));
    m_comboSerialBaud.AddString(_T("19200"));
    m_comboSerialBaud.AddString(_T("38400"));
    m_comboSerialBaud.AddString(_T("57600"));
    m_comboSerialBaud.AddString(_T("115200"));
    m_comboSerialBaud.SetCurSel(4); // default 115200

    RefreshComPorts();

    // Default parameters for Motor 1
    m_editM1Kp.SetWindowText(_T("48"));
    m_editM1Ki.SetWindowText(_T("65"));
    m_editM1Kd.SetWindowText(_T("1.2"));
    m_editM1Vel.SetWindowText(_T("50"));

    // Default parameters for Motor 2
    m_editM2Kp.SetWindowText(_T("48"));
    m_editM2Ki.SetWindowText(_T("65"));
    m_editM2Kd.SetWindowText(_T("1.2"));
    m_editM2Vel.SetWindowText(_T("50"));

    return TRUE;
}

void CDualMotorControlDlg::OnSysCommand(UINT nID, LPARAM lParam)
{
    if ((nID & 0xFFF0) == IDM_ABOUTBOX) {
        CAboutDlg dlgAbout;
        dlgAbout.DoModal();
    } else {
        CDialogEx::OnSysCommand(nID, lParam);
    }
}

void CDualMotorControlDlg::OnPaint()
{
    if (IsIconic()) {
        CPaintDC dc(this);
        SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);
        int cxIcon = GetSystemMetrics(SM_CXICON);
        int cyIcon = GetSystemMetrics(SM_CYICON);
        CRect rect;
        GetClientRect(&rect);
        int x = (rect.Width() - cxIcon + 1) / 2;
        int y = (rect.Height() - cyIcon + 1) / 2;
        dc.DrawIcon(x, y, m_hIcon);
    } else {
        CDialogEx::OnPaint();
        DrawWhiteGridGraph(m_picM1VelGraph, m_m1, RGB(0, 114, 206), _T("Motor 1 - Velocity (Tuning & Tracking)"));
        DrawWhiteGridGraph(m_picM2VelGraph, m_m2, RGB(214, 39, 40), _T("Motor 2 - Velocity (Tuning & Tracking)"));
    }
}

HCURSOR CDualMotorControlDlg::OnQueryDragIcon()
{
    return static_cast<HCURSOR>(m_hIcon);
}

//  COM Port Detection & Management

void CDualMotorControlDlg::RefreshComPorts()
{
    m_comboSerialName.ResetContent();
    for (int i = 1; i <= 32; i++) {
        CString sPort;
        sPort.Format(_T("COM%d"), i);
        HANDLE h = CreateFile(
            _T("\\\\.\\") + sPort,
            GENERIC_READ | GENERIC_WRITE,
            0, NULL, OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL, NULL
        );
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            m_comboSerialName.AddString(sPort);
        } else if (GetLastError() == ERROR_ACCESS_DENIED) {
            m_comboSerialName.AddString(sPort);
        }
    }
    if (m_comboSerialName.GetCount() > 0) {
        m_comboSerialName.SetCurSel(0);
    } else {
        m_comboSerialName.AddString(_T("COM1"));
        m_comboSerialName.SetCurSel(0);
    }
}

//  SerialCtrl Callbacks
void CDualMotorControlDlg::OnEventOpen(BOOL bSuccess)
{
    if (::IsWindow(m_hWnd)) {
        PostMessage(WM_USER_UART_STATUS, bSuccess ? UART_STATUS_CONNECTED : UART_STATUS_OPEN_FAILED, 0);
    }
}

void CDualMotorControlDlg::OnEventClose(BOOL /*bSuccess*/)
{
    if (::IsWindow(m_hWnd)) {
        PostMessage(WM_USER_UART_STATUS, UART_STATUS_DISCONNECTED, 0);
    }
}

void CDualMotorControlDlg::OnEventConnectionLost()
{
    if (::IsWindow(m_hWnd)) {
        PostMessage(WM_USER_UART_STATUS, UART_STATUS_LOST, 0);
    }
}

void CDualMotorControlDlg::OnEventRead(const void* inPacket, int inLength)
{
    if (inLength <= 0 || !inPacket) return;
    const BYTE* pBytes = static_cast<const BYTE*>(inPacket);

    {
        CSingleLock lock(&m_csQueue, TRUE);
        m_rxQueue.insert(m_rxQueue.end(), pBytes, pBytes + inLength);
    }

    if (::IsWindow(m_hWnd)) {
        PostMessage(WM_USER_UART_RX, 0, 0);
    }
}

void CDualMotorControlDlg::OnEventWrite(int /*nWritten*/)
{
}

//  UART Status & Alert Message Dispatch
afx_msg LRESULT CDualMotorControlDlg::OnUartStatusMessage(WPARAM wParam, LPARAM /*lParam*/)
{
    CString sPort, sBaud;
    if (m_comboSerialName.GetCurSel() != CB_ERR) {
        m_comboSerialName.GetLBText(m_comboSerialName.GetCurSel(), sPort);
    }
    if (m_comboSerialBaud.GetCurSel() != CB_ERR) {
        m_comboSerialBaud.GetLBText(m_comboSerialBaud.GetCurSel(), sBaud);
    }

    switch (wParam) {
    case UART_STATUS_CONNECTED:
    {
        m_staticPortStatus.SetWindowText(_T("Status: Connected"));
        m_btnOpen.SetWindowText(_T("Close Port"));

        CString msg;
        msg.Format(_T("UART: KET NOI UART\r\nCong: %s | Toc do Baud: %s bps | Cau hinh: 8-N-1"),
            (LPCTSTR)sPort, (LPCTSTR)sBaud);
        LogMessage(msg);
        break;
    }
    case UART_STATUS_DISCONNECTED:
    {
        m_bWaitingAck = false;
        KillTimer(TIMER_STM32_ACK_TIMEOUT);
        KillTimer(TIMER_RX_INCOMPLETE);
        m_streamBuf.clear();

        m_staticPortStatus.SetWindowText(_T("Status: Disconnected"));
        m_btnOpen.SetWindowText(_T("Open Port"));

        LogMessage(_T("UART: DA NGAT KET NOI UART"));
        break;
    }
    case UART_STATUS_LOST:
    {
        m_bWaitingAck = false;
        KillTimer(TIMER_STM32_ACK_TIMEOUT);
        KillTimer(TIMER_RX_INCOMPLETE);
        m_streamBuf.clear();

        // Dong cong giai phong handle an toan, khong goi lai callback OnEventClose
        ClosePort(FALSE);

        m_staticPortStatus.SetWindowText(_T("Status: Connection Lost"));
        m_btnOpen.SetWindowText(_T("Open Port"));

        RefreshComPorts();

        LogMessage(_T("MAT KET NOI UART"));
        LogMessage(_T("UART da bi ngat ket noi."));
        break;
    }
    case UART_STATUS_OPEN_FAILED:
    {
        m_bWaitingAck = false;
        KillTimer(TIMER_STM32_ACK_TIMEOUT);
        KillTimer(TIMER_RX_INCOMPLETE);
        m_streamBuf.clear();

        m_staticPortStatus.SetWindowText(_T("Status: Open Failed"));
        m_btnOpen.SetWindowText(_T("Open Port"));

        CString msg;
        msg.Format(_T("UART: MO CONG %s THAT BAI"), (LPCTSTR)sPort);
        LogMessage(msg);
        break;
    }
    default:
        break;
    }

    return 0;
}

//  Device Plug / Unplug Detection
BOOL CDualMotorControlDlg::OnDeviceChange(UINT nEventType, DWORD_PTR /*dwData*/)
{
    if (nEventType == DBT_DEVICEARRIVAL) {
        LogMessage(_T("Thiet bi phan cung duoc ket noi"));
        RefreshComPorts();
    }
    else if (nEventType == DBT_DEVICEREMOVECOMPLETE) {
        if (IsOpen()) {
            CString currentPort;
            if (m_comboSerialName.GetCurSel() != CB_ERR) {
                m_comboSerialName.GetLBText(m_comboSerialName.GetCurSel(), currentPort);
            }
            RefreshComPorts();

            BOOL bPortStillExists = FALSE;
            for (int i = 0; i < m_comboSerialName.GetCount(); i++) {
                CString s;
                m_comboSerialName.GetLBText(i, s);
                if (s.CompareNoCase(currentPort) == 0) {
                    bPortStillExists = TRUE;
                    break;
                }
            }

            if (!bPortStillExists) {
                // Cong COM dang ket noi vua bi rut ra
                OnEventConnectionLost();
            }
        } else {
            RefreshComPorts();
        }
    }
    return TRUE;
}

//  Timer Callback for STM32 ACK Timeout & Incomplete Frame
void CDualMotorControlDlg::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent == TIMER_STM32_ACK_TIMEOUT) {
        KillTimer(TIMER_STM32_ACK_TIMEOUT);
        if (m_bWaitingAck) {
            m_bWaitingAck = false;
            if (!m_streamBuf.empty() && m_streamBuf.size() < 18) {
                CString err;
                err.Format(_T("STM32 nhan/tra ve khong du 18 bytes (Chi nhan duoc %d/18 bytes)"), (int)m_streamBuf.size());
                LogMessage(err);
                LogFrame(_T("RX <- STM32 (THIEU BYTE)"), m_streamBuf.data(), (int)m_streamBuf.size());
                if (m_bHasSentFrame) {
                    LogFrame(_T("Frame 18 byte PC da gui"), m_lastSentFrame, 18);
                }
                m_streamBuf.clear();
            } else {
                CString msg;
                msg.Format(_T("STM32 chua nhan hoac khong phan hoi frame 18 bytes (CMD: %s, Motor %d)"),
                    (LPCTSTR)m_strLastSentCmd, (int)m_lastSentMotorId);
                LogMessage(msg);
                if (m_bHasSentFrame) {
                    LogFrame(_T("Frame 18 byte PC da gui"), m_lastSentFrame, 18);
                }
            }
        }
        return;
    }
    else if (nIDEvent == TIMER_RX_INCOMPLETE) {
        KillTimer(TIMER_RX_INCOMPLETE);
        if (!m_streamBuf.empty() && m_streamBuf.size() < 18) {
            CString err;
            err.Format(_T("Du lieu nhan tu STM32 khong du 18 bytes (Chi nhan duoc %d/18 bytes)"), (int)m_streamBuf.size());
            LogMessage(err);
            LogFrame(_T("RX <- STM32 (THIEU BYTE)"), m_streamBuf.data(), (int)m_streamBuf.size());
            if (m_bHasSentFrame) {
                LogFrame(_T("Frame 18 byte PC da gui"), m_lastSentFrame, 18);
            }
            m_streamBuf.clear();
        }
        return;
    }
    CDialogEx::OnTimer(nIDEvent);
}

//  UART Message Dispatch
afx_msg LRESULT CDualMotorControlDlg::OnUartRxMessage(WPARAM /*wParam*/, LPARAM /*lParam*/)
{
    std::vector<BYTE> localBuf;
    {
        CSingleLock lock(&m_csQueue, TRUE);
        localBuf.swap(m_rxQueue);
    }

    if (!localBuf.empty()) {
        ProcessData(localBuf.data(), static_cast<int>(localBuf.size()));
    }
    return 0;
}

//  Logging Helpers
void CDualMotorControlDlg::LogMessage(const CString& message)
{
    if (!::IsWindow(m_editReceive.GetSafeHwnd())) return;

    CString full = message + _T("\r\n");

    int len = m_editReceive.GetWindowTextLength();
    if (len > 32000) {
        m_editReceive.SetWindowText(_T(""));
        len = 0;
    }
    m_editReceive.SetSel(len, len);
    m_editReceive.ReplaceSel(full);
}

void CDualMotorControlDlg::LogFrame(const CString& prefix, const BYTE* pFrame, int nLen, const CString& desc)
{
    CString hex;
    for (int i = 0; i < nLen; i++) {
        CString b;
        b.Format(_T("%02X "), pFrame[i]);
        hex += b;
    }
    CString line;
    if (!desc.IsEmpty())
        line.Format(_T("%s [%dB]: %s(%s)"), (LPCTSTR)prefix, nLen, (LPCTSTR)hex, (LPCTSTR)desc);
    else
        line.Format(_T("%s [%dB]: %s"), (LPCTSTR)prefix, nLen, (LPCTSTR)hex);

    LogMessage(line);
}

//  Build & Send 18-byte Frame
bool CDualMotorControlDlg::BuildAndSendFrame(BYTE motorId, const BYTE* pCmd, const BYTE* pData, bool isSYN)
{
    m_nLastSentMotorId = motorId;
    m_lastSentMotorId = motorId;

    BYTE frame[18];
    frame[0] = 0x02;                          // STX
    memcpy(&frame[1], pCmd, 4);               // CMD
    frame[5] = motorId;                       // OPT[0] = Motor ID (1 or 2)
    frame[6] = 0x00;                          // OPT[1]
    frame[7] = 0x00;                          // OPT[2]
    memcpy(&frame[8], pData, 8);              // DATA[8]
    frame[16] = isSYN ? 0x16 : 0x06;          // SYN (0x16) or ACK (0x06)
    frame[17] = 0x03;                         // ETX

    CString cmdStr((const char*)pCmd, 4);
    CString desc;
    desc.Format(_T("Motor %d - CMD: %s"), motorId, (LPCTSTR)cmdStr);

    if (!IsOpen()) {
        LogFrame(_T("Frame 18 byte (Chua mo COM)"), frame, 18,desc);
        LogMessage(_T("UART: Chua ket noi cong UART, khong the gui frame 18 bytes xuong STM32"));
        AfxMessageBox(_T("Chua ket noi cong UART"), MB_ICONWARNING);
        return false;
    }

    memcpy(m_lastSentFrame, frame, 18);
    m_bHasSentFrame = true;
    LogFrame(_T("TX -> STM32"), frame, 18, desc);

    int nWritten = WriteComm(frame, 18);
    if (nWritten != 18) {
        CString err;
        err.Format(_T("UART: Gui khong du 18 bytes xuong STM32 (Chi gui duoc %d/18 bytes)"), nWritten);
        LogMessage(err);
        return false;
    }

    // Kich hoat timeout 1.5 giay cho STM32 phan hoi frame 18 bytes
    m_bWaitingAck = true;
    m_strLastSentCmd = cmdStr;
    SetTimer(TIMER_STM32_ACK_TIMEOUT, 1500, NULL);

    return true;
}

//  Process Incoming Data
void CDualMotorControlDlg::ProcessData(const BYTE* pData, int nLen)
{
    KillTimer(TIMER_RX_INCOMPLETE);
    m_streamBuf.insert(m_streamBuf.end(), pData, pData + nLen);

    while (m_streamBuf.size() >= 18) {
        if (m_streamBuf[0] != 0x02 || m_streamBuf[17] != 0x03) {
            if (m_bWaitingAck) {
                KillTimer(TIMER_STM32_ACK_TIMEOUT);
                m_bWaitingAck = false;
            }
            LogFrame(_T("RX <- STM32 (LOI FRAME)"), m_streamBuf.data(), 18, _T("Sai STX/ETX"));
            LogMessage(_T("Frame 18 bytes STM32 gui lai bi sai sot (Sai STX 0x02 hoac ETX 0x03)"));
            if (m_bHasSentFrame) {
                LogFrame(_T("Frame 18 byte PC da gui"), m_lastSentFrame, 18);
            }
            m_streamBuf.erase(m_streamBuf.begin());
            while (!m_streamBuf.empty() && m_streamBuf[0] != 0x02) {
                m_streamBuf.erase(m_streamBuf.begin());
            }
            continue;
        }

        // Da nhan du 18 bytes co STX va ETX hop le
        BYTE packet[18];
        memcpy(packet, m_streamBuf.data(), 18);
        m_streamBuf.erase(m_streamBuf.begin(), m_streamBuf.begin() + 18);

        // Huy timer timeout vi da nhan duoc phan hoi
        if (m_bWaitingAck) {
            KillTimer(TIMER_STM32_ACK_TIMEOUT);
            m_bWaitingAck = false;
        }

        char cmd[5] = {0};
        memcpy(cmd, &packet[1], 4);
        CString sCmd(cmd);

        BYTE motorId = packet[5];
        if (motorId != 1 && motorId != 2) {
            motorId = (BYTE)m_nLastSentMotorId;
        }

        MotorState& motor = (motorId == 2) ? m_m2 : m_m1;
        CStatic& statusPid = (motorId == 2) ? m_staticM2PidStatus : m_staticM1PidStatus;
        CStatic& statusOp  = (motorId == 2) ? m_staticM2OpStatus  : m_staticM1OpStatus;
        CStatic& picGraph  = (motorId == 2) ? m_picM2VelGraph     : m_picM1VelGraph;
        CStatic& staticRms = (motorId == 2) ? m_staticM2Rms       : m_staticM1Rms;
        COLORREF curveColor = (motorId == 2) ? RGB(214, 39, 40) : RGB(0, 114, 206);
        CString graphTitle;
        graphTitle.Format(_T("Motor %d - Velocity (Tuning & Tracking)"), motorId);

        BYTE ackByte = packet[16];

        CString frameDesc;
        frameDesc.Format(_T("Motor %d - CMD: %s"), motorId, (LPCTSTR)sCmd);
        LogFrame(_T("RX <- STM32"), packet, 18, frameDesc);

        if (ackByte == 0x15) {
            LogMessage(_T("STM32 bao loi nhan du lieu (NAK 0x15) - Nhan thieu hoac sai sot frame 18 bytes"));
            if (m_bHasSentFrame) {
                LogFrame(_T("Frame 18 byte PC da gui"), m_lastSentFrame, 18);
            }
            continue;
        }

        if (sCmd == _T("SPID") || sCmd == _T("CSET") || sCmd == _T("CRUN") || sCmd == _T("CTUN")) {
            if (m_bHasSentFrame) {
                bool bCmdMatch = (sCmd == m_strLastSentCmd);
                bool bBytesMatch = (memcmp(&packet[0], &m_lastSentFrame[0], 16) == 0) &&
                                   (packet[17] == m_lastSentFrame[17]) &&
                                   (ackByte == 0x16 || ackByte == 0x06);
                if (!bCmdMatch || !bBytesMatch) {
                    LogMessage(_T("Frame 18 bytes STM32 gui lai CO SAI SOT so voi frame PC da gui"));
                    LogFrame(_T("Frame 18 byte PC da gui"), m_lastSentFrame, 18);
                    if (sCmd == _T("SPID") || sCmd == _T("CTUN")) {
                        statusPid.SetWindowText(_T("Loi du lieu tu STM32."));
                    } else {
                        statusOp.SetWindowText(_T("Loi du lieu tu STM32."));
                    }
                    continue;
                }
                LogMessage(_T("STM32 da nhan du 18 bytes va gui lai chinh xac"));
            } else {
                LogMessage(_T("STM32 da nhan du 18 bytes va phan hoi thanh cong"));
            }
        }
        else if (sCmd == _T("GPID") || sCmd == _T("GRMS")) {
            LogMessage(_T("STM32 da gui du 18 bytes du lieu"));
        }
        else {
            LogMessage(_T("Frame 18 bytes STM32 gui lai bi sai ma lenh (CMD khong hop le)"));
            if (m_bHasSentFrame) {
                LogFrame(_T("Frame 18 byte PC da gui"), m_lastSentFrame, 18);
            }
            continue;
        }

        if (sCmd == _T("SPID")) {
            double rxKp = packet[8] + (double)packet[9] / 10.0;
            double rxKi = packet[10] + (double)packet[11] / 10.0;
            double power = pow(10.0, (double)packet[14]);
            if (power == 0) power = 1.0;
            double rxKd = packet[12] + (double)packet[13] / power;

            CString verifyMsg;
            verifyMsg.Format(_T("STM32 - MOTOR %d: Kp=%.2f, Ki=%.2f, Kd=%.3f -> Du lieu nhan dung"),
                motorId, rxKp, rxKi, rxKd);
            LogMessage(verifyMsg);
            statusPid.SetWindowText(_T("Luu thong so PID tren STM32 thanh cong."));
        }
        else if (sCmd == _T("CSET")) {
            UINT16 rxVel = (packet[12] << 8) | packet[13];
            CString verifyMsg;
            verifyMsg.Format(_T("STM32 - MOTOR %d: Vel_Ref=%u -> Thong so van toc dung"),
                motorId, rxVel);
            LogMessage(verifyMsg);
            statusOp.SetWindowText(_T("Luu van toc tren STM32 thanh cong."));
        }
        else if (sCmd == _T("CRUN")) {
            CString msg;
            msg.Format(_T("STM32 - MOTOR %d: Da nhan lenh RUN (ACK 0x06) - Dong co dang chay"), motorId);
            LogMessage(msg);
            statusOp.SetWindowText(_T("Dong co dang thuc thi van toc"));
        }
        else if (sCmd == _T("CTUN")) {
            CString msg;
            msg.Format(_T("STM32 - MOTOR %d: Da nhan lenh TUNING (ACK 0x06) - Dang do PID!"), motorId);
            LogMessage(msg);
            statusPid.SetWindowText(_T("Dang thuc hien Tuning PID"));
        }
        else if (sCmd == _T("GPID")) {
            UINT16 nTotal = (packet[8] << 8) | packet[9];
            UINT16 nIndex = (packet[10] << 8) | packet[11];
            UINT16 nVal   = (packet[14] << 8) | packet[15];

            if (nIndex < MAX_GRAPH_POINTS) {
                motor.plotTime[nIndex] = nIndex * 0.05;
                motor.plotData[nIndex] = (double)nVal;
                if (nIndex >= motor.nPts) {
                    motor.nPts = nIndex + 1;
                }
            }

            if (nIndex + 1 >= nTotal || nIndex >= MAX_GRAPH_POINTS - 1) {
                DrawWhiteGridGraph(picGraph, motor, curveColor, graphTitle);
                CString doneMsg;
                doneMsg.Format(_T("GPID - MOTOR %d: Da nhan du %u diem Step Response tu STM32"), motorId, nTotal);
                LogMessage(doneMsg);
                statusPid.SetWindowText(_T("Nhan du du lieu Step Response"));
            } else if (nIndex % 20 == 0) {
                DrawWhiteGridGraph(picGraph, motor, curveColor, graphTitle);
            }
        }
        else if (sCmd == _T("GRMS")) {
            UINT16 nTotal = (packet[8] << 8) | packet[9];
            UINT16 nIndex = (packet[10] << 8) | packet[11];
            UINT16 nRms   = (packet[12] << 8) | packet[13];
            UINT16 nVel   = (packet[14] << 8) | packet[15];

            motor.nRmsValue = nRms;
            CString rmsStr;
            rmsStr.Format(_T("%u"), nRms);
            staticRms.SetWindowText(rmsStr);

            if (nIndex < MAX_GRAPH_POINTS) {
                motor.plotTime[nIndex] = nIndex * 0.05;
                motor.plotData[nIndex] = (double)nVel;
                if (nIndex >= motor.nPts) {
                    motor.nPts = nIndex + 1;
                }
            }

            if (nIndex + 1 >= nTotal || nIndex >= MAX_GRAPH_POINTS - 1) {
                DrawWhiteGridGraph(picGraph, motor, curveColor, graphTitle);
                CString doneMsg;
                doneMsg.Format(_T("GRMS - MOTOR %d: Nhan du %u diem van toc. RMS = %u"), motorId, nTotal, nRms);
                LogMessage(doneMsg);
                statusOp.SetWindowText(_T("Nhan du du lieu van toc & RMS."));
            } else if (nIndex % 20 == 0) {
                DrawWhiteGridGraph(picGraph, motor, curveColor, graphTitle);
            }
        }
    }

    if (!m_streamBuf.empty() && !m_bWaitingAck) {
        SetTimer(TIMER_RX_INCOMPLETE, 500, NULL);
    }
}

//  White Background & Grid Graph Drawing (Double-buffered GDI)
void CDualMotorControlDlg::DrawWhiteGridGraph(CStatic& picCtrl, const MotorState& motor, COLORREF curveColor, const CString& title)
{
    if (!picCtrl.GetSafeHwnd()) return;

    CRect rc;
    picCtrl.GetClientRect(&rc);
    if (rc.Width() <= 0 || rc.Height() <= 0) return;

    CClientDC dcClient(&picCtrl);
    CDC dcMem;
    dcMem.CreateCompatibleDC(&dcClient);
    CBitmap bmp;
    bmp.CreateCompatibleBitmap(&dcClient, rc.Width(), rc.Height());
    CBitmap* pOldBmp = dcMem.SelectObject(&bmp);

    // Phông nền trắng (Pure White Background)
    dcMem.FillSolidRect(&rc, RGB(255, 255, 255));

    // Outer subtle border
    CPen penBorder(PS_SOLID, 1, RGB(200, 205, 210));
    CPen* pOldPen = dcMem.SelectObject(&penBorder);
    dcMem.SelectStockObject(NULL_BRUSH);
    dcMem.Rectangle(&rc);

    // Margins for axes and labels
    int marginL = 50;
    int marginR = 25;
    int marginT = 30;
    int marginB = 28;

    CRect plotRc(rc.left + marginL, rc.top + marginT, rc.right - marginR, rc.bottom - marginB);

    // Fill Plot Area Pure White
    dcMem.FillSolidRect(&plotRc, RGB(255, 255, 255));

    // Determine scale
    double yMax = (motor.dVelRef > 0) ? motor.dVelRef * 1.25 : 65.0;
    for (int i = 0; i < motor.nPts; i++) {
        if (motor.plotData[i] > yMax) yMax = motor.plotData[i] * 1.15;
    }
    if (yMax <= 0) yMax = 65.0;

    double xMax = (motor.nPts > 0 && motor.plotTime[motor.nPts - 1] > 0)
        ? motor.plotTime[motor.nPts - 1] * 1.1 : 10.0;
    if (xMax <= 0) xMax = 10.0;

    // Vẽ Ô Lưới (Subtle Grid Lines)
    CPen penGrid(PS_DOT, 1, RGB(225, 230, 235));
    dcMem.SelectObject(&penGrid);

    CFont fontGrid;
    fontGrid.CreatePointFont(75, _T("Segoe UI"));
    CFont* pOldFont = dcMem.SelectObject(&fontGrid);
    dcMem.SetBkMode(TRANSPARENT);
    dcMem.SetTextColor(RGB(110, 115, 120));

    // Horizontal Grid Lines & Y-ticks
    const int numYDiv = 5;
    for (int i = 0; i <= numYDiv; i++) {
        int y = plotRc.bottom - (int)((double)i / numYDiv * plotRc.Height());
        dcMem.MoveTo(plotRc.left, y);
        dcMem.LineTo(plotRc.right, y);

        double val = (yMax / numYDiv) * i;
        CString lbl;
        lbl.Format(_T("%.0f"), val);
        CRect txtRc(plotRc.left - 46, y - 7, plotRc.left - 4, y + 8);
        dcMem.DrawText(lbl, &txtRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    // Vertical Grid Lines & X-ticks
    const int numXDiv = 8;
    for (int i = 0; i <= numXDiv; i++) {
        int x = plotRc.left + (int)((double)i / numXDiv * plotRc.Width());
        dcMem.MoveTo(x, plotRc.top);
        dcMem.LineTo(x, plotRc.bottom);

        double val = (xMax / numXDiv) * i;
        CString lbl;
        lbl.Format(_T("%.1f"), val);
        CRect txtRc(x - 20, plotRc.bottom + 4, x + 20, plotRc.bottom + 20);
        dcMem.DrawText(lbl, &txtRc, DT_CENTER | DT_TOP | DT_SINGLELINE);
    }

    //Coordinate Axes
    CPen penAxis(PS_SOLID, 1, RGB(70, 75, 80));
    dcMem.SelectObject(&penAxis);
    dcMem.MoveTo(plotRc.left, plotRc.top);
    dcMem.LineTo(plotRc.left, plotRc.bottom);
    dcMem.LineTo(plotRc.right, plotRc.bottom);

    // Target Velocity Ref Line (Dashed Orange Line)
    if (motor.dVelRef > 0) {
        CPen penRef(PS_DASH, 1, RGB(230, 108, 0));
        dcMem.SelectObject(&penRef);
        int yRef = plotRc.bottom - (int)((motor.dVelRef / yMax) * plotRc.Height());
        if (yRef >= plotRc.top && yRef <= plotRc.bottom) {
            dcMem.MoveTo(plotRc.left, yRef);
            dcMem.LineTo(plotRc.right, yRef);
        }
    }

    // Measured Velocity Curve (Solid thickness 2)
    if (motor.nPts > 1) {
        CPen penCurve(PS_SOLID, 2, curveColor);
        dcMem.SelectObject(&penCurve);

        for (int i = 0; i < motor.nPts; i++) {
            double tx = (xMax > 0) ? (motor.plotTime[i] / xMax) : 0;
            double ty = (yMax > 0) ? (motor.plotData[i] / yMax) : 0;
            if (tx < 0) tx = 0; if (tx > 1.0) tx = 1.0;
            if (ty < 0) ty = 0; if (ty > 1.0) ty = 1.0;

            int px = plotRc.left + (int)(tx * plotRc.Width());
            int py = plotRc.bottom - (int)(ty * plotRc.Height());

            if (i == 0) dcMem.MoveTo(px, py);
            else        dcMem.LineTo(px, py);
        }
    }

    // Title and Legend
    CFont fontTitle;
    fontTitle.CreatePointFont(85, _T("Segoe UI Bold"));
    dcMem.SelectObject(&fontTitle);
    dcMem.SetTextColor(RGB(30, 35, 40));
    dcMem.TextOut(plotRc.left, rc.top + 8, title);

    // Legend
    CFont fontLegend;
    fontLegend.CreatePointFont(75, _T("Segoe UI"));
    dcMem.SelectObject(&fontLegend);

    // Curve Legend
    int legendX = plotRc.right - 180;
    int legendY = rc.top + 9;
    CPen penCurveLegend(PS_SOLID, 2, curveColor);
    dcMem.SelectObject(&penCurveLegend);
    dcMem.MoveTo(legendX, legendY + 5);
    dcMem.LineTo(legendX + 18, legendY + 5);
    dcMem.SetTextColor(RGB(60, 65, 70));
    dcMem.TextOut(legendX + 22, legendY, _T("Actual Velocity"));

    // Ref Legend
    int legendRefX = legendX + 100;
    CPen penRefLegend(PS_DASH, 1, RGB(230, 108, 0));
    dcMem.SelectObject(&penRefLegend);
    dcMem.MoveTo(legendRefX, legendY + 5);
    dcMem.LineTo(legendRefX + 18, legendY + 5);
    dcMem.TextOut(legendRefX + 22, legendY, _T("Ref"));

    // Blit to screen
    dcClient.BitBlt(0, 0, rc.Width(), rc.Height(), &dcMem, 0, 0, SRCCOPY);

    // Restore GDI objects
    dcMem.SelectObject(pOldPen);
    dcMem.SelectObject(pOldFont);
    dcMem.SelectObject(pOldBmp);
}

//  Serial Open / Close
void CDualMotorControlDlg::OnBnClickedButtonOpen()
{
    if (IsOpen()) {
        m_bWaitingAck = false;
        KillTimer(TIMER_STM32_ACK_TIMEOUT);
        KillTimer(TIMER_RX_INCOMPLETE);
        m_streamBuf.clear();
        ClosePort();
        return;
    }

    if (m_comboSerialName.GetCurSel() == CB_ERR || m_comboSerialBaud.GetCurSel() == CB_ERR) {
        LogMessage(_T("UART: Chon cong COM va Baudrate"));
        AfxMessageBox(_T("Chon cong COM va Baudrate"), MB_ICONWARNING);
        return;
    }

    CString sPort, sBaud;
    m_comboSerialName.GetLBText(m_comboSerialName.GetCurSel(), sPort);
    m_comboSerialBaud.GetLBText(m_comboSerialBaud.GetCurSel(), sBaud);

    int baud = _ttoi(sBaud);
    if (baud <= 0) baud = 115200;

    CString strDevice;
    strDevice.Format(_T("\\\\.\\%s"), (LPCTSTR)sPort);

    if (!OpenPort(strDevice, baud)) {
        CString msg;
        msg.Format(_T("UART: Khong the mo cong %s"), (LPCTSTR)sPort);
        AfxMessageBox(msg, MB_ICONERROR);
    }
}

//  Motor 1 Handlers
void CDualMotorControlDlg::OnBnClickedButtonM1Send()
{
    CString sKp, sKi, sKd;
    m_editM1Kp.GetWindowText(sKp);
    m_editM1Ki.GetWindowText(sKi);
    m_editM1Kd.GetWindowText(sKd);

    double dKp = _tstof(sKp);
    double dKi = _tstof(sKi);
    double dKd = _tstof(sKd);

    m_m1.dLastSentKp = dKp;
    m_m1.dLastSentKi = dKi;
    m_m1.dLastSentKd = dKd;

    BYTE data[8] = {0};
    data[0] = (BYTE)(int)dKp;
    data[1] = (BYTE)((int)(dKp * 10.0) % 10);
    data[2] = (BYTE)(int)dKi;
    data[3] = (BYTE)((int)(dKi * 10.0) % 10);
    data[4] = (BYTE)(int)dKd;
    data[5] = (BYTE)((int)(dKd * 1000.0) % 1000);
    data[6] = 3;
    data[7] = 0;

    if (!BuildAndSendFrame(1, (const BYTE*)"SPID", data, true)) {
        return;
    }

    CString msg;
    msg.Format(_T("PC -> MOTOR 1: Gui SPID Kp=%.3f, Ki=%.3f, Kd=%.3f"), dKp, dKi, dKd);
    LogMessage(msg);
    m_staticM1PidStatus.SetWindowText(_T("Da gui SPID M1"));
}

void CDualMotorControlDlg::OnBnClickedButtonM1Tuning()
{
    BYTE data[8] = {0};
    if (!BuildAndSendFrame(1, (const BYTE*)"CTUN", data, true)) {
        return;
    }
    LogMessage(_T("PC -> MOTOR 1: Yeu cau chay Tuning PID (CTUN)"));
    m_staticM1PidStatus.SetWindowText(_T("Da gui CTUN M1"));
}

void CDualMotorControlDlg::OnBnClickedButtonM1GetPid()
{
    BYTE data[8] = {0};
    m_m1.nPts = 0;
    if (!BuildAndSendFrame(1, (const BYTE*)"GPID", data, true)) {
        return;
    }
    LogMessage(_T("PC -> MOTOR 1: Yeu cau lay du lieu Step Response (GPID)"));
    m_staticM1PidStatus.SetWindowText(_T("Da gui GPID M1"));
}

void CDualMotorControlDlg::OnBnClickedButtonM1Sendvel()
{
    CString sVel;
    m_editM1Vel.GetWindowText(sVel);
    UINT16 iVel = (UINT16)_ttoi(sVel);

    m_m1.nLastSentVel = iVel;
    m_m1.dVelRef = (double)iVel;

    BYTE data[8] = {0};
    // bDATA[2..3]=Acc=0, bDATA[4..5]=Vel, bDATA[6..7]=Pos=0
    data[4] = (BYTE)(iVel >> 8);
    data[5] = (BYTE)(iVel & 0xFF);

    if (!BuildAndSendFrame(1, (const BYTE*)"CSET", data, true)) {
        return;
    }

    CString msg;
    msg.Format(_T("PC -> MOTOR 1: Gui CSET Vel_Ref=%u"), iVel);
    LogMessage(msg);
    m_staticM1OpStatus.SetWindowText(_T("Da gui CSET M1"));

    DrawWhiteGridGraph(m_picM1VelGraph, m_m1, RGB(0, 114, 206), _T("Motor 1 - Velocity (Tuning & Tracking)"));
}

void CDualMotorControlDlg::OnBnClickedButtonM1Run()
{
    BYTE data[8] = {0};
    if (!BuildAndSendFrame(1, (const BYTE*)"CRUN", data, true)) {
        return;
    }
    LogMessage(_T("PC -> MOTOR 1: Yeu cau chay dong co 1 theo van toc dat (CRUN)"));
    m_staticM1OpStatus.SetWindowText(_T("Da gui CRUN M1"));
}

void CDualMotorControlDlg::OnBnClickedButtonM1GetRms()
{
    BYTE data[8] = {0};
    m_m1.nPts = 0;
    if (!BuildAndSendFrame(1, (const BYTE*)"GRMS", data, true)) {
        return;
    }
    LogMessage(_T("PC -> MOTOR 1: Yeu cau lay du lieu van toc & RMS (GRMS)"));
    m_staticM1OpStatus.SetWindowText(_T("Da gui GRMS M1"));
}

//  Motor 2 Handlers
void CDualMotorControlDlg::OnBnClickedButtonM2Send()
{
    CString sKp, sKi, sKd;
    m_editM2Kp.GetWindowText(sKp);
    m_editM2Ki.GetWindowText(sKi);
    m_editM2Kd.GetWindowText(sKd);

    double dKp = _tstof(sKp);
    double dKi = _tstof(sKi);
    double dKd = _tstof(sKd);

    m_m2.dLastSentKp = dKp;
    m_m2.dLastSentKi = dKi;
    m_m2.dLastSentKd = dKd;

    BYTE data[8] = {0};
    data[0] = (BYTE)(int)dKp;
    data[1] = (BYTE)((int)(dKp * 10.0) % 10);
    data[2] = (BYTE)(int)dKi;
    data[3] = (BYTE)((int)(dKi * 10.0) % 10);
    data[4] = (BYTE)(int)dKd;
    data[5] = (BYTE)((int)(dKd * 1000.0) % 1000);
    data[6] = 3;
    data[7] = 0;

    if (!BuildAndSendFrame(2, (const BYTE*)"SPID", data, true)) {
        return;
    }

    CString msg;
    msg.Format(_T("PC -> MOTOR 2: Gui SPID Kp=%.3f, Ki=%.3f, Kd=%.3f"), dKp, dKi, dKd);
    LogMessage(msg);
    m_staticM2PidStatus.SetWindowText(_T("Da gui SPID M2"));
}

void CDualMotorControlDlg::OnBnClickedButtonM2Tuning()
{
    BYTE data[8] = {0};
    if (!BuildAndSendFrame(2, (const BYTE*)"CTUN", data, true)) {
        return;
    }
    LogMessage(_T("PC -> MOTOR 2: Yeu cau chay Tuning PID (CTUN)"));
    m_staticM2PidStatus.SetWindowText(_T("Da gui CTUN M2"));
}

void CDualMotorControlDlg::OnBnClickedButtonM2GetPid()
{
    BYTE data[8] = {0};
    m_m2.nPts = 0;
    if (!BuildAndSendFrame(2, (const BYTE*)"GPID", data, true)) {
        return;
    }
    LogMessage(_T("PC -> MOTOR 2: Yeu cau lay du lieu Step Response (GPID)"));
    m_staticM2PidStatus.SetWindowText(_T("Da gui GPID M2"));
}

void CDualMotorControlDlg::OnBnClickedButtonM2Sendvel()
{
    CString sVel;
    m_editM2Vel.GetWindowText(sVel);
    UINT16 iVel = (UINT16)_ttoi(sVel);

    m_m2.nLastSentVel = iVel;
    m_m2.dVelRef = (double)iVel;

    BYTE data[8] = {0};
    // bDATA[2..3]=Acc=0, bDATA[4..5]=Vel, bDATA[6..7]=Pos=0
    data[4] = (BYTE)(iVel >> 8);
    data[5] = (BYTE)(iVel & 0xFF);

    if (!BuildAndSendFrame(2, (const BYTE*)"CSET", data, true)) {
        return;
    }

    CString msg;
    msg.Format(_T("PC -> MOTOR 2: Gui CSET Vel_Ref=%u"), iVel);
    LogMessage(msg);
    m_staticM2OpStatus.SetWindowText(_T("Da gui CSET M2"));

    DrawWhiteGridGraph(m_picM2VelGraph, m_m2, RGB(214, 39, 40), _T("Motor 2 - Velocity (Tuning & Tracking)"));
}

void CDualMotorControlDlg::OnBnClickedButtonM2Run()
{
    BYTE data[8] = {0};
    if (!BuildAndSendFrame(2, (const BYTE*)"CRUN", data, true)) {
        return;
    }
    LogMessage(_T("PC -> MOTOR 2: Yeu cau chay dong co 2 theo van toc dat (CRUN)"));
    m_staticM2OpStatus.SetWindowText(_T("Da gui CRUN M2"));
}

void CDualMotorControlDlg::OnBnClickedButtonM2GetRms()
{
    BYTE data[8] = {0};
    m_m2.nPts = 0;
    if (!BuildAndSendFrame(2, (const BYTE*)"GRMS", data, true)) {
        return;
    }
    LogMessage(_T("PC -> MOTOR 2: Yeu cau lay du lieu van toc & RMS (GRMS)"));
    m_staticM2OpStatus.SetWindowText(_T("Da gui GRMS M2"));
}
