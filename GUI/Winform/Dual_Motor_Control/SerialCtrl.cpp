#include "pch.h"
#include "SerialCtrl.h"

SerialCtrl::SerialCtrl()
    : m_hComm(INVALID_HANDLE_VALUE)
    , m_pThread(NULL)
    , m_bIsConnected(FALSE)
    , m_bThreadAlive(FALSE)
{
}

SerialCtrl::~SerialCtrl()
{
    ClosePort(FALSE);
}

BOOL SerialCtrl::IsOpen() const
{
    return m_bIsConnected;
}

BOOL SerialCtrl::OpenPort(LPCTSTR lpszPortName, DWORD dwBaudRate)
{
    if (m_bIsConnected) {
        ClosePort();
    }

    CString strPort;
    if (_tcsnicmp(lpszPortName, _T("\\\\.\\"), 4) != 0) {
        strPort.Format(_T("\\\\.\\%s"), lpszPortName);
    } else {
        strPort = lpszPortName;
    }

    m_hComm = CreateFile(
        strPort,
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (m_hComm == INVALID_HANDLE_VALUE) {
        OnEventOpen(FALSE);
        return FALSE;
    }

    DCB dcb = {0};
    dcb.DCBlength = sizeof(DCB);
    if (!GetCommState(m_hComm, &dcb)) {
        CloseHandle(m_hComm);
        m_hComm = INVALID_HANDLE_VALUE;
        OnEventOpen(FALSE);
        return FALSE;
    }

    dcb.BaudRate = dwBaudRate;
    dcb.ByteSize = 8;
    dcb.Parity   = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary  = TRUE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;

    if (!SetCommState(m_hComm, &dcb)) {
        CloseHandle(m_hComm);
        m_hComm = INVALID_HANDLE_VALUE;
        OnEventOpen(FALSE);
        return FALSE;
    }

    COMMTIMEOUTS timeouts = {0};
    timeouts.ReadIntervalTimeout = 20;
    timeouts.ReadTotalTimeoutConstant = 50;
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.WriteTotalTimeoutConstant = 50;
    timeouts.WriteTotalTimeoutMultiplier = 10;
    SetCommTimeouts(m_hComm, &timeouts);

    PurgeComm(m_hComm, PURGE_TXCLEAR | PURGE_RXCLEAR);

    m_bIsConnected = TRUE;
    m_bThreadAlive = TRUE;

    m_pThread = AfxBeginThread(ThreadProc, this);
    if (m_pThread == NULL) {
        ClosePort();
        OnEventOpen(FALSE);
        return FALSE;
    }

    OnEventOpen(TRUE);
    return TRUE;
}

void SerialCtrl::ClosePort(BOOL bNotify)
{
    if (!m_bIsConnected && m_hComm == INVALID_HANDLE_VALUE) return;

    m_bThreadAlive = FALSE;
    m_bIsConnected = FALSE;

    if (m_hComm != INVALID_HANDLE_VALUE) {
        CancelIo(m_hComm);
        CloseHandle(m_hComm);
        m_hComm = INVALID_HANDLE_VALUE;
    }

    if (m_pThread != NULL) {
        WaitForSingleObject(m_pThread->m_hThread, 300);
        m_pThread = NULL;
    }

    if (bNotify) {
        OnEventClose(TRUE);
    }
}

int SerialCtrl::WriteComm(const void* pData, int nLength)
{
    if (!m_bIsConnected || m_hComm == INVALID_HANDLE_VALUE) return 0;

    DWORD dwWritten = 0;
    if (WriteFile(m_hComm, pData, nLength, &dwWritten, NULL)) {
        OnEventWrite(dwWritten);
        return (int)dwWritten;
    } else {
        DWORD dwErr = GetLastError();
        if (dwErr != ERROR_SUCCESS && dwErr != ERROR_IO_PENDING) {
            if (m_bThreadAlive && m_bIsConnected) {
                m_bThreadAlive = FALSE;
                m_bIsConnected = FALSE;
                OnEventConnectionLost();
            }
        }
        return 0;
    }
}

UINT SerialCtrl::ThreadProc(LPVOID pParam)
{
    SerialCtrl* pThis = reinterpret_cast<SerialCtrl*>(pParam);
    if (pThis) {
        pThis->ReadLoop();
    }
    return 0;
}

void SerialCtrl::ReadLoop()
{
    BYTE buffer[512];
    DWORD dwBytesRead = 0;

    while (m_bThreadAlive && m_bIsConnected) {
        if (ReadFile(m_hComm, buffer, sizeof(buffer), &dwBytesRead, NULL)) {
            if (dwBytesRead > 0) {
                OnEventRead(buffer, (int)dwBytesRead);
            }
        } else {
            DWORD dwError = GetLastError();
            if (dwError != ERROR_SUCCESS && dwError != ERROR_IO_PENDING) {
                if (m_bThreadAlive && m_bIsConnected) {
                    m_bThreadAlive = FALSE;
                    m_bIsConnected = FALSE;
                    OnEventConnectionLost();
                }
                break;
            }
        }
        Sleep(5);
    }
}
