#pragma once

#ifndef __AFXWIN_H__
    #error "include 'pch.h' before including this file for PCH"
#endif

#include "resource.h"

class CDualMotorControlApp : public CWinApp
{
public:
    CDualMotorControlApp();

    virtual BOOL InitInstance();
    DECLARE_MESSAGE_MAP()
};

extern CDualMotorControlApp theApp;
