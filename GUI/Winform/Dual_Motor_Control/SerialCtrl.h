#pragma once
#include <afxwin.h>

class SerialCtrl
{
public:
    SerialCtrl();
    virtual ~SerialCtrl();

    BOOL OpenPort(LPCTSTR lpszPortName, DWORD dwBaudRate);
    void ClosePort(BOOL bNotify = TRUE);
    BOOL IsOpen() const;
    int WriteComm(const void* pData, int nLength);

    // Virtual event callbacks
    virtual void OnEventOpen(BOOL bSuccess) {}
    virtual void OnEventClose(BOOL bSuccess) {}
    virtual void OnEventRead(const void* inPacket, int inLength) {}
    virtual void OnEventWrite(int nWritten) {}
    virtual void OnEventConnectionLost() {}

protected:
    HANDLE m_hComm;
    CWinThread* m_pThread;
    BOOL m_bIsConnected;
    volatile BOOL m_bThreadAlive;

    static UINT ThreadProc(LPVOID pParam);
    void ReadLoop();
};
