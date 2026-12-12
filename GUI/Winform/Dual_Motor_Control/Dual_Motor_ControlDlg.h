#pragma once

#include "resource.h"
#include "SerialCtrl.h"
#include <vector>
#include <dbt.h>

#define WM_USER_UART_RX         (WM_USER + 101)
#define WM_USER_UART_STATUS     (WM_USER + 102)
#define TIMER_STM32_ACK_TIMEOUT 1001
#define TIMER_RX_INCOMPLETE     1002
#define MAX_GRAPH_POINTS        1000

enum UartStatusType {
    UART_STATUS_CONNECTED    = 1,
    UART_STATUS_DISCONNECTED = 2,
    UART_STATUS_LOST         = 3,
    UART_STATUS_OPEN_FAILED  = 4
};

struct MotorState {
    int    motorId = 1;
    double dLastSentKp = 0.0;
    double dLastSentKi = 0.0;
    double dLastSentKd = 0.0;
    UINT16 nLastSentVel = 0;
    int    nRmsValue = 0;
    double dVelRef = 0.0;

    int    nPts = 0;
    double plotTime[MAX_GRAPH_POINTS];
    double plotData[MAX_GRAPH_POINTS];
};

class CDualMotorControlDlg : public CDialogEx, public SerialCtrl
{
public:
    CDualMotorControlDlg(CWnd* pParent = nullptr);
    ~CDualMotorControlDlg();

    enum { IDD = IDD_DUAL_MOTOR_CONTROL_DIALOG };

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnSysCommand(UINT nID, LPARAM lParam);
    afx_msg void OnPaint();
    afx_msg HCURSOR OnQueryDragIcon();
    DECLARE_MESSAGE_MAP()

private:
    HICON m_hIcon;

    // ---- Controls ----
    CComboBox  m_comboSerialName;
    CComboBox  m_comboSerialBaud;
    CButton    m_btnOpen;
    CStatic    m_staticPortStatus;

    CEdit      m_editReceive;
    CFont      m_fontLog;

    // Motor 1 Controls
    CEdit      m_editM1Kp;
    CEdit      m_editM1Ki;
    CEdit      m_editM1Kd;
    CStatic    m_staticM1PidStatus;

    CEdit      m_editM1Vel;
    CStatic    m_staticM1Rms;
    CStatic    m_staticM1OpStatus;

    // Motor 2 Controls
    CEdit      m_editM2Kp;
    CEdit      m_editM2Ki;
    CEdit      m_editM2Kd;
    CStatic    m_staticM2PidStatus;

    CEdit      m_editM2Vel;
    CStatic    m_staticM2Rms;
    CStatic    m_staticM2OpStatus;

    // Graphs
    CStatic    m_picM1VelGraph;
    CStatic    m_picM2VelGraph;

    // Motor States
    MotorState m_m1;
    MotorState m_m2;
    int        m_nLastSentMotorId;

    // Protocol RX queue & buffer
    std::vector<BYTE> m_rxQueue;
    std::vector<BYTE> m_streamBuf;
    CCriticalSection  m_csQueue;

    // ACK / Timeout Monitoring
    bool      m_bWaitingAck = false;
    bool      m_bHasSentFrame = false;
    BYTE      m_lastSentFrame[18] = {0};
    CString   m_strLastSentCmd;
    BYTE      m_lastSentMotorId = 1;

    // ---- SerialCtrl Overrides ----
    virtual void OnEventOpen(BOOL bSuccess);
    virtual void OnEventClose(BOOL bSuccess);
    virtual void OnEventRead(const void* inPacket, int inLength);
    virtual void OnEventWrite(int nWritten);
    virtual void OnEventConnectionLost();

    // ---- Window Messages ----
    afx_msg LRESULT OnUartRxMessage(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnUartStatusMessage(WPARAM wParam, LPARAM lParam);
    afx_msg BOOL OnDeviceChange(UINT nEventType, DWORD_PTR dwData);
    afx_msg void OnTimer(UINT_PTR nIDEvent);

    // ---- Button Handlers ----
    afx_msg void OnBnClickedButtonOpen();

    // Motor 1
    afx_msg void OnBnClickedButtonM1Send();
    afx_msg void OnBnClickedButtonM1Tuning();
    afx_msg void OnBnClickedButtonM1GetPid();
    afx_msg void OnBnClickedButtonM1Sendvel();
    afx_msg void OnBnClickedButtonM1Run();
    afx_msg void OnBnClickedButtonM1GetRms();

    // Motor 2
    afx_msg void OnBnClickedButtonM2Send();
    afx_msg void OnBnClickedButtonM2Tuning();
    afx_msg void OnBnClickedButtonM2GetPid();
    afx_msg void OnBnClickedButtonM2Sendvel();
    afx_msg void OnBnClickedButtonM2Run();
    afx_msg void OnBnClickedButtonM2GetRms();

    // ---- Helper Methods ----
    void RefreshComPorts();
    void LogFrame(const CString& prefix, const BYTE* pFrame, int nLen, const CString& desc = _T(""));
    void LogMessage(const CString& message);
    bool BuildAndSendFrame(BYTE motorId, const BYTE* pCmd, const BYTE* pData, bool isSYN = true);
    void ProcessData(const BYTE* pData, int nLen);

    void DrawWhiteGridGraph(CStatic& picCtrl, const MotorState& motor, COLORREF curveColor, const CString& title);
};
