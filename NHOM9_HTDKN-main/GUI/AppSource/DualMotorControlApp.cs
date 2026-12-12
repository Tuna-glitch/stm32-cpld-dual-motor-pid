using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Globalization;
using System.IO.Ports;
using System.Management;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;

namespace DualMotorControlApp
{
    internal sealed class ComPortItem
    {
        public string PortName { get; set; }
        public string FriendlyName { get; set; }
        public bool IsBluetooth { get; set; }

        public override string ToString()
        {
            return string.IsNullOrEmpty(FriendlyName) ? PortName : FriendlyName;
        }
    }

    internal sealed class MotorState //Lưu trạng thái và thông số của từng kênh
    {
        public byte MotorId { get; private set; }
        public ushort EncPpr { get; set; }
        public double GearRatio { get; set; }
        public ushort RpmMax { get; set; }
        public byte ProfileType { get; set; }   // 0=Const, 1=Trapezoid, 2=Sine
        public double VelRef { get; set; }      // Vref / Vmax (RPM)
        public double Param1 { get; set; }      // Trap: Acc (RPM/s), Sine: Vmin (RPM)
        public double Param2Sec { get; set; }   // Trap: Time (s), Sine: Period (s)
        public byte Dir { get; set; }
        public ushort RmsValue { get; set; }
        public int LatestVel { get; set; }
        public readonly List<double> TimePts = new List<double>();
        public readonly List<double> VelPts = new List<double>();
        public readonly List<double> RefPts = new List<double>();

        public MotorState(byte motorId)
        {
            MotorId = motorId;
            EncPpr = 11;
            if (motorId == 2)
            {
                GearRatio = 1.0;
                RpmMax = 6000;
                ProfileType = 0;
                VelRef = 3000.0;
                Param1 = 2000.0;
                Param2Sec = 12.0;
            }
            else
            {
                GearRatio = 103.0;
                RpmMax = 60;
                ProfileType = 0;
                VelRef = 50.0;
                Param1 = 50.0;
                Param2Sec = 12.0;
            }
        }
    }

    internal sealed class VelocityGraphPanel : Panel //Panel vẽ đồ thị vận tốc
    {
        private readonly MotorState _motor;
        private readonly Color _curveColor;
        private readonly string _title;

        public VelocityGraphPanel(MotorState motor, Color curveColor, string title)
        {
            _motor = motor;
            _curveColor = curveColor;
            _title = title;
            DoubleBuffered = true;
            ResizeRedraw = true;
            BackColor = Color.White;
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.Clear(Color.White);

            Rectangle rc = ClientRectangle;
            if (rc.Width < 120 || rc.Height < 100) return;

            using (Pen borderPen = new Pen(Color.FromArgb(200, 205, 210), 1f))
            {
                g.DrawRectangle(borderPen, 0, 0, rc.Width - 1, rc.Height - 1);
            }

            int marginL = 54;
            int marginR = 20;
            int marginT = 30;
            int marginB = 28;
            Rectangle plotRc = new Rectangle(
                marginL,
                marginT,
                Math.Max(10, rc.Width - marginL - marginR),
                Math.Max(10, rc.Height - marginT - marginB));

            double peakPos = (_motor.VelRef > 0) ? _motor.VelRef * 1.25 : 65.0;
            double peakNeg = 0.0;
            for (int i = 0; i < _motor.VelPts.Count; i++)
            {
                double v = _motor.VelPts[i];
                if (v > peakPos) peakPos = v * 1.15;
                if (v < peakNeg) peakNeg = v * 1.15;
            }
            for (int i = 0; i < _motor.RefPts.Count; i++)
            {
                double r = _motor.RefPts[i];
                if (r * 1.2 > peakPos) peakPos = r * 1.2;
                if (r * 1.2 < peakNeg) peakNeg = r * 1.2;
            }
            if (peakPos < 20.0) peakPos = 20.0;
            double yMax = peakPos;
            double yMin = (peakNeg < -1.0) ? Math.Min(peakNeg, -peakPos) : 0.0;
            if (yMin < 0.0)
            {
                yMax = Math.Max(yMax, -yMin);
            }
            double ySpan = Math.Max(1.0, yMax - yMin);

            double lastTime = (_motor.TimePts.Count > 0) ? _motor.TimePts[_motor.TimePts.Count - 1] : 0.0;
            double xMax = Math.Max(10.0, lastTime * 1.05);

            using (Pen gridPen = new Pen(Color.FromArgb(225, 230, 235), 1f) { DashStyle = DashStyle.Dot })
            using (Font tickFont = new Font("Segoe UI", 7.5f))
            using (Brush tickBrush = new SolidBrush(Color.FromArgb(110, 115, 120)))
            {
                int numYDiv = (yMin < 0.0) ? 6 : 5;
                StringFormat rightFmt = new StringFormat { Alignment = StringAlignment.Far, LineAlignment = StringAlignment.Center };
                for (int i = 0; i <= numYDiv; i++)
                {
                    int y = plotRc.Bottom - (int)((double)i / numYDiv * plotRc.Height);
                    g.DrawLine(gridPen, plotRc.Left, y, plotRc.Right, y);
                    double val = yMin + (ySpan / numYDiv) * i;
                    g.DrawString(val.ToString("0", CultureInfo.InvariantCulture), tickFont, tickBrush,
                        new RectangleF(2, y - 8, plotRc.Left - 6, 16), rightFmt);
                }

                const int numXDiv = 8;
                StringFormat topCenterFmt = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Near };
                for (int i = 0; i <= numXDiv; i++)
                {
                    int x = plotRc.Left + (int)((double)i / numXDiv * plotRc.Width);
                    g.DrawLine(gridPen, x, plotRc.Top, x, plotRc.Bottom);
                    double val = (xMax / numXDiv) * i;
                    g.DrawString(val.ToString("0.0", CultureInfo.InvariantCulture), tickFont, tickBrush,
                        new RectangleF(x - 20, plotRc.Bottom + 4, 40, 18), topCenterFmt);
                }
            }

            using (Pen axisPen = new Pen(Color.FromArgb(70, 75, 80), 1.2f))
            {
                g.DrawLine(axisPen, plotRc.Left, plotRc.Top, plotRc.Left, plotRc.Bottom);
                g.DrawLine(axisPen, plotRc.Left, plotRc.Bottom, plotRc.Right, plotRc.Bottom);
                if (yMin < 0.0)
                {
                    int yZero = plotRc.Bottom - (int)(((0.0 - yMin) / ySpan) * plotRc.Height);
                    g.DrawLine(axisPen, plotRc.Left, yZero, plotRc.Right, yZero);
                }
            }

            // Reference Curve (Dynamic RefPts if available, otherwise flat horizontal line)
            using (Pen refPen = new Pen(Color.FromArgb(230, 108, 0), 1.6f) { DashStyle = DashStyle.Dash })
            {
                if (_motor.RefPts.Count > 1 && _motor.RefPts.Count == _motor.TimePts.Count)
                {
                    PointF[] rPts = new PointF[_motor.RefPts.Count];
                    for (int i = 0; i < _motor.RefPts.Count; i++)
                    {
                        double tx = Math.Max(0.0, Math.Min(1.0, _motor.TimePts[i] / xMax));
                        double ty = Math.Max(0.0, Math.Min(1.0, (_motor.RefPts[i] - yMin) / ySpan));
                        rPts[i] = new PointF(
                            plotRc.Left + (float)(tx * plotRc.Width),
                            plotRc.Bottom - (float)(ty * plotRc.Height));
                    }
                    g.DrawLines(refPen, rPts);
                }
                else if (_motor.VelRef > 0)
                {
                    int yRef = plotRc.Bottom - (int)(((_motor.VelRef - yMin) / ySpan) * plotRc.Height);
                    if (yRef >= plotRc.Top && yRef <= plotRc.Bottom)
                    {
                        g.DrawLine(refPen, plotRc.Left, yRef, plotRc.Right, yRef);
                    }
                }
            }

            if (_motor.VelPts.Count > 1)
            {
                PointF[] pts = new PointF[_motor.VelPts.Count];
                for (int i = 0; i < _motor.VelPts.Count; i++)
                {
                    double tx = Math.Max(0.0, Math.Min(1.0, _motor.TimePts[i] / xMax));
                    double ty = Math.Max(0.0, Math.Min(1.0, (_motor.VelPts[i] - yMin) / ySpan));
                    pts[i] = new PointF(
                        plotRc.Left + (float)(tx * plotRc.Width),
                        plotRc.Bottom - (float)(ty * plotRc.Height));
                }
                using (Pen curvePen = new Pen(_curveColor, 2f))
                {
                    g.DrawLines(curvePen, pts);
                }
            }

            using (Font titleFont = new Font("Segoe UI", 8.5f, FontStyle.Bold))
            using (Brush titleBrush = new SolidBrush(Color.FromArgb(30, 35, 40)))
            using (Font legendFont = new Font("Segoe UI", 7.5f))
            using (Brush legendBrush = new SolidBrush(Color.FromArgb(60, 65, 70)))
            {
                g.DrawString(_title, titleFont, titleBrush, plotRc.Left, 7);

                int legendX = Math.Max(plotRc.Left + 210, plotRc.Right - 175);
                int legendY = 9;
                using (Pen curveLegendPen = new Pen(_curveColor, 2f))
                {
                    g.DrawLine(curveLegendPen, legendX, legendY + 6, legendX + 18, legendY + 6);
                }
                g.DrawString("Actual", legendFont, legendBrush, legendX + 22, legendY);

                int refX = legendX + 78;
                using (Pen refLegendPen = new Pen(Color.FromArgb(230, 108, 0), 1.6f) { DashStyle = DashStyle.Dash })
                {
                    g.DrawLine(refLegendPen, refX, legendY + 6, refX + 18, legendY + 6);
                }
                g.DrawString("Ref", legendFont, legendBrush, refX + 22, legendY);
            }
        }
    }

    public sealed class MainForm : Form // Tạo cửa sổ chính WinForms, thanh kết nối UART
    {
        private const byte FRAME_STX = 0x02;
        private const byte FRAME_ETX = 0x03;
        private const byte FRAME_SYN = 0x16;
        private const byte FRAME_ACK = 0x06;
        private const byte FRAME_NAK = 0x15;
        private const int FRAME_LEN = 18;
        private const int MAX_GRAPH_POINTS = 1024;

        private readonly SerialPort _serial = new SerialPort();
        private readonly List<byte> _streamBuf = new List<byte>();

        private readonly MotorState _m1 = new MotorState(1);
        private readonly MotorState _m2 = new MotorState(2);

        private readonly Timer _ackTimer = new Timer();
        private readonly Timer _incompleteTimer = new Timer();
        private readonly Timer _autoPollTimer = new Timer();
        private readonly Timer _autoTunFetchTimer = new Timer();

        private bool _waitingAck;
        private bool _hasSentFrame;
        private byte[] _lastSentFrame = new byte[FRAME_LEN];
        private string _lastSentCmd = string.Empty;
        private byte _lastSentMotorId = 1;

        private bool _m1Running;
        private bool _m2Running;
        private byte _nextPollMotorId = 1;
        private bool _suppressBurstHex;
        private byte _pendingTunFetchMotorId;

        private ComboBox _comboPort;
        private ComboBox _comboBaud;
        private Button _btnOpen;
        private Button _btnRefresh;
        private CheckBox _chkAutoGraph;
        private Label _lblPortStatus;
        private TextBox _txtLog;

        private MotorUiControls _uiM1;
        private MotorUiControls _uiM2;

        private sealed class MotorUiControls
        {
            public TextBox TxtPpr;
            public TextBox TxtGear;
            public TextBox TxtRpmMax;
            public Label LblMotorStatus;

            public TextBox TxtKp;
            public TextBox TxtKi;
            public TextBox TxtKd;
            public TextBox TxtTunVel;
            public Label LblPidStatus;

            public ComboBox CmbProfile;
            public ComboBox CmbDir;
            public Label LblParam1;
            public TextBox TxtVel;
            public Label LblParam2;
            public TextBox TxtParam1;
            public Label LblParam3;
            public TextBox TxtParam2;
            public Label LblActualVel;
            public Label LblRms;
            public Label LblOpStatus;
            public VelocityGraphPanel Graph;
        }

        public MainForm()
        {
            Text = "Dual Motor PID Velocity Control (STM32F407 + MAX II CPLD)";
            StartPosition = FormStartPosition.CenterScreen;
            Size = new Size(1280, 920);
            MinimumSize = new Size(1120, 820);
            Font = new Font("Segoe UI", 9f);
            BackColor = Color.FromArgb(245, 247, 250);

            _ackTimer.Interval = 4500;
            _ackTimer.Tick += AckTimer_Tick;

            _incompleteTimer.Interval = 500;
            _incompleteTimer.Tick += IncompleteTimer_Tick;

            _autoPollTimer.Interval = 1200;
            _autoPollTimer.Tick += AutoPollTimer_Tick;
            _autoPollTimer.Start();

            _autoTunFetchTimer.Interval = 5300;
            _autoTunFetchTimer.Tick += AutoTunFetchTimer_Tick;

            _serial.DataBits = 8;
            _serial.Parity = Parity.None;
            _serial.StopBits = StopBits.One;
            _serial.Handshake = Handshake.None;
            _serial.ReadBufferSize = 16384;
            _serial.WriteBufferSize = 4096;
            _serial.ReadTimeout = 500;
            _serial.WriteTimeout = 500;
            _serial.DataReceived += Serial_DataReceived;

            BuildUi();
            RefreshComPorts();
        }

        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            CloseSerialSafe();
            base.OnFormClosing(e);
        }

        private void BuildUi()
        {
            TableLayoutPanel root = new TableLayoutPanel
            {
                Dock = DockStyle.Fill,
                ColumnCount = 1,
                RowCount = 3,
                Padding = new Padding(10)
            };
            root.RowStyles.Add(new RowStyle(SizeType.Absolute, 62));
            root.RowStyles.Add(new RowStyle(SizeType.Percent, 75));
            root.RowStyles.Add(new RowStyle(SizeType.Percent, 25));
            Controls.Add(root);

            // Top Serial + Dual-Motor Quick Bar
            GroupBox grpSerial = new GroupBox
            {
                Text = "UART Connection (115200 8-N-1, 18-byte Frame)",
                Dock = DockStyle.Fill
            };
            root.Controls.Add(grpSerial, 0, 0);

            FlowLayoutPanel serialFlow = new FlowLayoutPanel
            {
                Dock = DockStyle.Fill,
                FlowDirection = FlowDirection.LeftToRight,
                WrapContents = false,
                Padding = new Padding(8, 6, 8, 4)
            };
            grpSerial.Controls.Add(serialFlow);

            serialFlow.Controls.Add(new Label { Text = "COM:", AutoSize = true, Margin = new Padding(0, 6, 4, 0) });
            _comboPort = new ComboBox
            {
                DropDownStyle = ComboBoxStyle.DropDownList,
                Width = 285,
                Margin = new Padding(0, 2, 6, 0)
            };
            serialFlow.Controls.Add(_comboPort);

            _btnRefresh = new Button { Text = "Refresh", Width = 72, Height = 26, Margin = new Padding(0, 1, 10, 0) };
            _btnRefresh.Click += (s, e) => RefreshComPorts();
            serialFlow.Controls.Add(_btnRefresh);

            serialFlow.Controls.Add(new Label { Text = "Baud:", AutoSize = true, Margin = new Padding(0, 6, 4, 0) });
            _comboBaud = new ComboBox
            {
                DropDownStyle = ComboBoxStyle.DropDownList,
                Width = 82,
                Margin = new Padding(0, 2, 8, 0)
            };
            _comboBaud.Items.AddRange(new object[] { "9600", "19200", "38400", "57600", "115200" });
            _comboBaud.SelectedIndex = 4;
            serialFlow.Controls.Add(_comboBaud);

            _btnOpen = new Button
            {
                Text = "Open Port",
                Width = 92,
                Height = 26,
                BackColor = Color.FromArgb(0, 120, 212),
                ForeColor = Color.White,
                FlatStyle = FlatStyle.Flat,
                Margin = new Padding(0, 1, 10, 0)
            };
            _btnOpen.Click += BtnOpen_Click;
            serialFlow.Controls.Add(_btnOpen);

            _lblPortStatus = new Label
            {
                Text = "Disconnected",
                AutoSize = true,
                Font = new Font("Segoe UI", 9f, FontStyle.Bold),
                ForeColor = Color.FromArgb(150, 40, 40),
                Margin = new Padding(0, 6, 12, 0)
            };
            serialFlow.Controls.Add(_lblPortStatus);

            _chkAutoGraph = new CheckBox
            {
                Text = "Auto Graph",
                Checked = true,
                AutoSize = true,
                Margin = new Padding(0, 5, 10, 0)
            };
            serialFlow.Controls.Add(_chkAutoGraph);

            // Middle: Dual Motors Split
            TableLayoutPanel motorsPanel = new TableLayoutPanel
            {
                Dock = DockStyle.Fill,
                ColumnCount = 2,
                RowCount = 1,
                Margin = new Padding(0, 4, 0, 4)
            };
            motorsPanel.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50));
            motorsPanel.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50));
            root.Controls.Add(motorsPanel, 0, 1);

            _uiM1 = CreateMotorPanel(_m1, "Motor 1", Color.FromArgb(0, 114, 206), "48", "65", "1.2", "50", "50");
            _uiM2 = CreateMotorPanel(_m2, "Motor 2", Color.FromArgb(214, 39, 40), "0.25", "1.2", "0.01", "2000", "3000");

            motorsPanel.Controls.Add(WrapMotorCard("Motor 1 (ID = 1)", _uiM1, _m1, Color.FromArgb(0, 114, 206)), 0, 0);
            motorsPanel.Controls.Add(WrapMotorCard("Motor 2 (ID = 2)", _uiM2, _m2, Color.FromArgb(214, 39, 40)), 1, 0);

            // Bottom: Communication Monitor
            GroupBox grpLog = new GroupBox
            {
                Text = "Communication Monitor (18-Byte Protocol TX/RX)",
                Dock = DockStyle.Fill
            };
            root.Controls.Add(grpLog, 0, 2);

            TableLayoutPanel logLayout = new TableLayoutPanel
            {
                Dock = DockStyle.Fill,
                ColumnCount = 2,
                RowCount = 1,
                Padding = new Padding(6)
            };
            logLayout.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
            logLayout.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 115));
            grpLog.Controls.Add(logLayout);

            _txtLog = new TextBox
            {
                Multiline = true,
                ReadOnly = true,
                ScrollBars = ScrollBars.Vertical,
                Dock = DockStyle.Fill,
                Font = new Font("Consolas", 8.5f),
                BackColor = Color.White
            };
            logLayout.Controls.Add(_txtLog, 0, 0);

            FlowLayoutPanel logBtns = new FlowLayoutPanel
            {
                Dock = DockStyle.Fill,
                FlowDirection = FlowDirection.TopDown,
                Padding = new Padding(6, 0, 0, 0)
            };
            logLayout.Controls.Add(logBtns, 1, 0);

            Button btnClearLog = new Button { Text = "Clear Log", Width = 96, Height = 28 };
            btnClearLog.Click += (s, e) => _txtLog.Clear();
            logBtns.Controls.Add(btnClearLog);
        }

        private MotorUiControls CreateMotorPanel(
            MotorState motor,
            string label,
            Color curveColor,
            string kp,
            string ki,
            string kd,
            string stepVel,
            string refVel)
        {
            ComboBox cmbProfile = new ComboBox
            {
                DropDownStyle = ComboBoxStyle.DropDownList,
                Width = 112
            };
            cmbProfile.Items.AddRange(new object[]
            {
                "Const Vel",
                "Trapezoid",
                "Sine Wave"
            });
            cmbProfile.SelectedIndex = 0;

            ComboBox cmbDir = new ComboBox
            {
                DropDownStyle = ComboBoxStyle.DropDownList,
                Width = 78
            };
            cmbDir.Items.AddRange(new object[] { "CW (0)", "CCW (1)" });
            cmbDir.SelectedIndex = 0;

            MotorUiControls ui = new MotorUiControls
            {
                TxtPpr = new TextBox { Text = motor.EncPpr.ToString(CultureInfo.InvariantCulture), Width = 46 },
                TxtGear = new TextBox { Text = motor.GearRatio.ToString("0.#", CultureInfo.InvariantCulture), Width = 52 },
                TxtRpmMax = new TextBox { Text = motor.RpmMax.ToString(CultureInfo.InvariantCulture), Width = 52 },
                LblMotorStatus = new Label { Text = "Ready", AutoSize = true, ForeColor = Color.DimGray },

                TxtKp = new TextBox { Text = kp, Width = 54 },
                TxtKi = new TextBox { Text = ki, Width = 54 },
                TxtKd = new TextBox { Text = kd, Width = 58 },
                TxtTunVel = new TextBox { Text = stepVel, Width = 54 },
                LblPidStatus = new Label { Text = "Ready", AutoSize = true, ForeColor = Color.DimGray },

                CmbProfile = cmbProfile,
                CmbDir = cmbDir,
                LblParam1 = new Label { Text = "Ref (RPM):", AutoSize = true, Anchor = AnchorStyles.Left },
                TxtVel = new TextBox { Text = refVel, Width = 58 },
                LblParam2 = new Label { Text = "Acc:", AutoSize = true, Anchor = AnchorStyles.Left, Margin = new Padding(8, 4, 2, 0) },
                TxtParam1 = new TextBox { Text = motor.Param1.ToString("0", CultureInfo.InvariantCulture), Width = 56, Enabled = false },
                LblParam3 = new Label { Text = "Time(s):", AutoSize = true, Anchor = AnchorStyles.Left, Margin = new Padding(8, 4, 2, 0) },
                TxtParam2 = new TextBox { Text = motor.Param2Sec.ToString("0.0", CultureInfo.InvariantCulture), Width = 54, Enabled = false },
                LblActualVel = new Label { Text = "0 RPM", AutoSize = true, Font = new Font("Segoe UI", 9f, FontStyle.Bold), ForeColor = curveColor },
                LblRms = new Label { Text = "0", AutoSize = true, Font = new Font("Segoe UI", 9f, FontStyle.Bold) },
                LblOpStatus = new Label { Text = "Idle", AutoSize = true, ForeColor = Color.DimGray },
                Graph = new VelocityGraphPanel(motor, curveColor, label + " - Velocity (RPM vs Time s)")
                {
                    Dock = DockStyle.Fill
                }
            };

            cmbProfile.SelectedIndexChanged += (s, e) => UpdateProfileInputLabels(motor, ui);
            return ui;
        }

        private void UpdateProfileInputLabels(MotorState motor, MotorUiControls ui)
        {
            int idx = ui.CmbProfile.SelectedIndex;
            motor.ProfileType = (byte)idx;
            if (idx == 1) // Bipolar Trapezoid (45% +, 10% zero dwell, 45% -)
            {
                ui.LblParam1.Text = "Vmax (RPM):";
                ui.LblParam2.Text = "Acc (RPM/s):";
                ui.TxtParam1.Text = (motor.RpmMax > 500) ? "2000" : "50";
                ui.TxtParam1.Enabled = true;
                ui.LblParam3.Text = "Time (s):";
                ui.TxtParam2.Text = "12.0";
                ui.TxtParam2.Enabled = true;
            }
            else if (idx == 2) // Sine Wave
            {
                ui.LblParam1.Text = "Vmax (RPM):";
                ui.LblParam2.Text = "Vmin (RPM):";
                ui.TxtParam1.Text = (motor.RpmMax > 500) ? "1000" : "15";
                ui.TxtParam1.Enabled = true;
                ui.LblParam3.Text = "Period (s):";
                ui.TxtParam2.Text = "4.0";
                ui.TxtParam2.Enabled = true;
            }
            else // Const Vel
            {
                ui.LblParam1.Text = "Ref (RPM):";
                ui.LblParam2.Text = "Param 2:";
                ui.TxtParam1.Enabled = false;
                ui.LblParam3.Text = "Param 3:";
                ui.TxtParam2.Enabled = false;
            }
            PreviewProfileOnGraph(motor, ui);
        }

        private static void PreviewProfileOnGraph(MotorState motor, MotorUiControls ui)
        {
            double vMax, p1, p2;
            if (!TryParseDouble(ui.TxtVel.Text, out vMax) || vMax < 0) vMax = 50.0;
            if (!TryParseDouble(ui.TxtParam1.Text, out p1) || p1 < 0) p1 = 50.0;
            if (!TryParseDouble(ui.TxtParam2.Text, out p2) || p2 < 0.5) p2 = 12.0;
            p2 = Math.Max(0.5, Math.Min(60.0, p2));

            motor.VelRef = vMax;
            motor.Param1 = p1;
            motor.Param2Sec = p2;
            motor.TimePts.Clear();
            motor.VelPts.Clear();
            motor.RefPts.Clear();

            double dt = 0.05;
            int pts = 200;
            if (motor.ProfileType == 1)
            {
                dt = (p2 > 30.0) ? 0.10 : 0.05;
                pts = Math.Max(20, Math.Min(600, (int)Math.Round(p2 / dt) + 1));
            }
            else if (motor.ProfileType == 2)
            {
                double previewSpan = Math.Max(10.0, p2);
                dt = (previewSpan > 30.0) ? 0.10 : 0.05;
                pts = Math.Max(20, Math.Min(600, (int)Math.Round(previewSpan / dt) + 1));
            }

            for (int i = 0; i < pts; i++)
            {
                double t = i * dt;
                motor.TimePts.Add(t);
                motor.VelPts.Add(0.0);
                motor.RefPts.Add(EvalProfilePreview(motor.ProfileType, vMax, p1, p2, t));
            }
            ui.Graph.Invalidate();
            ui.Graph.Update();
        }

        private static double EvalTrapezoidHalf(double localT, double halfDur, double vMax, double acc)
        {
            if (acc <= 0.0 || vMax <= 0.0 || halfDur <= 0.0) return 0.0;
            double tAcc = vMax / acc;
            double vPeak = vMax;
            if (2.0 * tAcc > halfDur)
            {
                tAcc = 0.5 * halfDur;
                vPeak = acc * tAcc;
            }
            double tDecStart = halfDur - tAcc;
            if (localT < tAcc) return acc * localT;
            if (localT < tDecStart) return vPeak;
            return Math.Max(0.0, acc * (halfDur - localT));
        }

        internal static double EvalProfilePreview(byte profileType, double vMax, double param1, double param2Sec, double tSec)
        {
            if (profileType == 1) // Bipolar Trapezoid
            {
                double acc = (param1 > 0.0) ? param1 : vMax;
                double tTotal = (param2Sec >= 0.5) ? param2Sec : 12.0;
                if (tSec >= tTotal || acc <= 0.0 || vMax <= 0.0) return 0.0;
                double tHalf = 0.45 * tTotal;
                double tDwellEnd = 0.55 * tTotal;
                if (tSec < tHalf) return EvalTrapezoidHalf(tSec, tHalf, vMax, acc);
                if (tSec < tDwellEnd) return 0.0;
                return -EvalTrapezoidHalf(tSec - tDwellEnd, tTotal - tDwellEnd, vMax, acc);
            }
            if (profileType == 2) // Sine Wave
            {
                double vMin = (param1 <= vMax) ? param1 : 0.0;
                double period = (param2Sec >= 0.5) ? param2Sec : 4.0;
                double vCenter = 0.5 * (vMax + vMin);
                double vAmp = 0.5 * (vMax - vMin);
                double phase = (tSec % period) / period;
                return vCenter - vAmp * Math.Cos(2.0 * Math.PI * phase);
            }
            return vMax;
        }

        private Control WrapMotorCard(string title, MotorUiControls ui, MotorState motor, Color accent)
        {
            GroupBox card = new GroupBox
            {
                Text = title,
                Dock = DockStyle.Fill,
                Padding = new Padding(6),
                Margin = new Padding(4)
            };

            TableLayoutPanel layout = new TableLayoutPanel
            {
                Dock = DockStyle.Fill,
                ColumnCount = 1,
                RowCount = 4
            };
            layout.RowStyles.Add(new RowStyle(SizeType.Absolute, 62));
            layout.RowStyles.Add(new RowStyle(SizeType.Absolute, 98));
            layout.RowStyles.Add(new RowStyle(SizeType.Absolute, 130));
            layout.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            card.Controls.Add(layout);

            // Section 0: Motor Hardware Specs (MSET)
            GroupBox grpMotor = new GroupBox { Text = "1. Motor Specs (MSET - before SPID)", Dock = DockStyle.Fill };
            FlowLayoutPanel motorFlow = new FlowLayoutPanel { Dock = DockStyle.Fill, WrapContents = false, Padding = new Padding(6, 5, 6, 2) };
            motorFlow.Controls.Add(new Label { Text = "PPR:", AutoSize = true, Margin = new Padding(0, 5, 2, 0) });
            ui.TxtPpr.Margin = new Padding(0, 2, 8, 0);
            motorFlow.Controls.Add(ui.TxtPpr);
            motorFlow.Controls.Add(new Label { Text = "Gear (1:x):", AutoSize = true, Margin = new Padding(0, 5, 2, 0) });
            ui.TxtGear.Margin = new Padding(0, 2, 8, 0);
            motorFlow.Controls.Add(ui.TxtGear);
            motorFlow.Controls.Add(new Label { Text = "RPM Max:", AutoSize = true, Margin = new Padding(0, 5, 2, 0) });
            ui.TxtRpmMax.Margin = new Padding(0, 2, 8, 0);
            motorFlow.Controls.Add(ui.TxtRpmMax);

            Button btnSetMotor = new Button { Text = "Set Motor", Width = 80, Height = 25, Margin = new Padding(0, 1, 8, 0) };
            btnSetMotor.Click += (s, e) => HandleSetMotorSpecs(motor, ui);
            motorFlow.Controls.Add(btnSetMotor);
            ui.LblMotorStatus.Margin = new Padding(2, 5, 0, 0);
            motorFlow.Controls.Add(ui.LblMotorStatus);
            grpMotor.Controls.Add(motorFlow);
            layout.Controls.Add(grpMotor, 0, 0);

            // Section 1: PID Gains + Constant-Velocity Step Tuning
            GroupBox grpPid = new GroupBox { Text = "2. PID Gains + Step Tuning (SPID / CTUN)", Dock = DockStyle.Fill };
            TableLayoutPanel pidGrid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 8, RowCount = 2, Padding = new Padding(6, 4, 6, 4) };
            pidGrid.RowStyles.Add(new RowStyle(SizeType.Absolute, 32));
            pidGrid.RowStyles.Add(new RowStyle(SizeType.Absolute, 36));
            pidGrid.Controls.Add(new Label { Text = "Kp:", AutoSize = true, Anchor = AnchorStyles.Left }, 0, 0);
            pidGrid.Controls.Add(ui.TxtKp, 1, 0);
            pidGrid.Controls.Add(new Label { Text = "Ki:", AutoSize = true, Anchor = AnchorStyles.Left }, 2, 0);
            pidGrid.Controls.Add(ui.TxtKi, 3, 0);
            pidGrid.Controls.Add(new Label { Text = "Kd:", AutoSize = true, Anchor = AnchorStyles.Left }, 4, 0);
            pidGrid.Controls.Add(ui.TxtKd, 5, 0);
            pidGrid.Controls.Add(new Label { Text = "Step Vel:", AutoSize = true, Anchor = AnchorStyles.Left, Margin = new Padding(8, 4, 2, 0) }, 6, 0);
            pidGrid.Controls.Add(ui.TxtTunVel, 7, 0);

            FlowLayoutPanel pidBtns = new FlowLayoutPanel { Dock = DockStyle.Fill, WrapContents = false };
            pidGrid.SetColumnSpan(pidBtns, 8);
            pidGrid.Controls.Add(pidBtns, 0, 1);

            Button btnSendPid = new Button { Text = "Send PID", Width = 84, Height = 26 };
            Button btnTuning = new Button { Text = "Tuning (Step)", Width = 98, Height = 26 };
            Button btnGetPid = new Button { Text = "Get PID", Width = 78, Height = 26 };
            btnSendPid.Click += (s, e) => HandleSendPid(motor, ui);
            btnTuning.Click += (s, e) => HandleTuning(motor, ui);
            btnGetPid.Click += (s, e) => HandleGetPid(motor, ui);

            pidBtns.Controls.Add(btnSendPid);
            pidBtns.Controls.Add(btnTuning);
            pidBtns.Controls.Add(btnGetPid);
            pidBtns.Controls.Add(ui.LblPidStatus);
            ui.LblPidStatus.Margin = new Padding(8, 6, 0, 0);

            grpPid.Controls.Add(pidGrid);
            layout.Controls.Add(grpPid, 0, 1);

            // Section 2: Motion Profile Run (Const / Trapezoid / Sine)
            GroupBox grpOp = new GroupBox { Text = "3. Run Profile (CSET / CRUN / GRMS)", Dock = DockStyle.Fill };
            TableLayoutPanel opGrid = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 8, RowCount = 3, Padding = new Padding(6, 4, 6, 4) };
            opGrid.RowStyles.Add(new RowStyle(SizeType.Absolute, 32));
            opGrid.RowStyles.Add(new RowStyle(SizeType.Absolute, 32));
            opGrid.RowStyles.Add(new RowStyle(SizeType.Absolute, 36));

            // Row 0: Profile, Dir, Vel, RMS
            opGrid.Controls.Add(new Label { Text = "Profile:", AutoSize = true, Anchor = AnchorStyles.Left }, 0, 0);
            opGrid.Controls.Add(ui.CmbProfile, 1, 0);
            opGrid.Controls.Add(new Label { Text = "Dir:", AutoSize = true, Anchor = AnchorStyles.Left, Margin = new Padding(6, 4, 2, 0) }, 2, 0);
            opGrid.Controls.Add(ui.CmbDir, 3, 0);
            opGrid.Controls.Add(new Label { Text = "Vel:", AutoSize = true, Anchor = AnchorStyles.Left, Margin = new Padding(8, 4, 2, 0) }, 4, 0);
            opGrid.Controls.Add(ui.LblActualVel, 5, 0);
            ui.LblActualVel.Margin = new Padding(2, 4, 6, 0);
            opGrid.Controls.Add(new Label { Text = "RMS:", AutoSize = true, Anchor = AnchorStyles.Left, Margin = new Padding(4, 4, 2, 0) }, 6, 0);
            opGrid.Controls.Add(ui.LblRms, 7, 0);
            ui.LblRms.Margin = new Padding(2, 4, 0, 0);

            // Row 1: Profile parameters
            opGrid.Controls.Add(ui.LblParam1, 0, 1);
            opGrid.Controls.Add(ui.TxtVel, 1, 1);
            opGrid.Controls.Add(ui.LblParam2, 2, 1);
            opGrid.Controls.Add(ui.TxtParam1, 3, 1);
            opGrid.Controls.Add(ui.LblParam3, 4, 1);
            opGrid.Controls.Add(ui.TxtParam2, 5, 1);

            // Row 2: Action buttons
            FlowLayoutPanel opBtns = new FlowLayoutPanel { Dock = DockStyle.Fill, WrapContents = false };
            opGrid.SetColumnSpan(opBtns, 8);
            opGrid.Controls.Add(opBtns, 0, 2);

            Button btnSetVel = new Button { Text = "Set Profile", Width = 84, Height = 26 };
            Button btnRun = new Button { Text = "Run", Width = 68, Height = 26, BackColor = accent, ForeColor = Color.White, FlatStyle = FlatStyle.Flat };
            Button btnStop = new Button { Text = "Stop (0)", Width = 72, Height = 26 };
            Button btnGetRms = new Button { Text = "Get RMS", Width = 78, Height = 26 };

            btnSetVel.Click += (s, e) => HandleSetProfile(motor, ui, false);
            btnRun.Click += (s, e) => HandleRun(motor, ui);
            btnStop.Click += (s, e) => HandleSetProfile(motor, ui, true);
            btnGetRms.Click += (s, e) => HandleGetRms(motor, ui);

            opBtns.Controls.Add(btnSetVel);
            opBtns.Controls.Add(btnRun);
            opBtns.Controls.Add(btnStop);
            opBtns.Controls.Add(btnGetRms);
            opBtns.Controls.Add(ui.LblOpStatus);
            ui.LblOpStatus.Margin = new Padding(8, 6, 0, 0);

            grpOp.Controls.Add(opGrid);
            layout.Controls.Add(grpOp, 0, 2);

            layout.Controls.Add(ui.Graph, 0, 3);
            return card;
        }

        private static List<ComPortItem> EnumeratePortsWithDescriptions()
        {
            Dictionary<string, string> friendlyMap = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            try
            {
                using (ManagementObjectSearcher searcher = new ManagementObjectSearcher(
                    "SELECT Name FROM Win32_PnPEntity WHERE Name LIKE '%(COM%'"))
                {
                    foreach (ManagementObject obj in searcher.Get())
                    {
                        string name = obj["Name"] as string;
                        if (string.IsNullOrEmpty(name)) continue;
                        Match m = Regex.Match(name, @"\((COM\d+)\)", RegexOptions.IgnoreCase);
                        if (m.Success)
                        {
                            string port = m.Groups[1].Value.ToUpperInvariant();
                            friendlyMap[port] = name;
                        }
                    }
                }
            }
            catch
            {
                // Fallback
            }

            List<ComPortItem> result = new List<ComPortItem>();
            string[] ports = SerialPort.GetPortNames();
            Array.Sort(ports, StringComparer.OrdinalIgnoreCase);

            foreach (string raw in ports)
            {
                string port = raw.Trim().ToUpperInvariant();
                if (string.IsNullOrEmpty(port)) continue;
                string desc;
                if (!friendlyMap.TryGetValue(port, out desc)) desc = port;
                bool isBt = desc.IndexOf("Bluetooth", StringComparison.OrdinalIgnoreCase) >= 0;
                result.Add(new ComPortItem
                {
                    PortName = port,
                    FriendlyName = string.Equals(desc, port, StringComparison.OrdinalIgnoreCase)
                        ? port
                        : string.Format(CultureInfo.InvariantCulture, "{0} - {1}", port, desc),
                    IsBluetooth = isBt
                });
            }

            result.Sort((a, b) =>
            {
                int btCmp = a.IsBluetooth.CompareTo(b.IsBluetooth);
                if (btCmp != 0) return btCmp;
                return string.Compare(a.PortName, b.PortName, StringComparison.OrdinalIgnoreCase);
            });

            return result;
        }

        private void RefreshComPorts()
        {
            ComPortItem prevItem = _comboPort.SelectedItem as ComPortItem;
            string prevPort = (prevItem != null) ? prevItem.PortName : null;
            _comboPort.Items.Clear();

            List<ComPortItem> list = EnumeratePortsWithDescriptions();
            foreach (ComPortItem item in list) _comboPort.Items.Add(item);

            if (_comboPort.Items.Count == 0)
            {
                _comboPort.Items.Add(new ComPortItem { PortName = "COM1", FriendlyName = "COM1 (Khong tim thay cong COM)", IsBluetooth = false });
                _comboPort.SelectedIndex = 0;
                LogMessage("CANH BAO: Khong phat hien cong COM USB-UART nao!");
                return;
            }

            int selectIdx = 0;
            if (!string.IsNullOrEmpty(prevPort))
            {
                for (int i = 0; i < _comboPort.Items.Count; i++)
                {
                    if (((ComPortItem)_comboPort.Items[i]).PortName == prevPort)
                    {
                        selectIdx = i;
                        break;
                    }
                }
            }
            _comboPort.SelectedIndex = selectIdx;
        }

        private void BtnOpen_Click(object sender, EventArgs e)
        {
            if (_serial.IsOpen)
            {
                CloseSerialSafe();
                return;
            }

            ComPortItem item = _comboPort.SelectedItem as ComPortItem;
            if (item == null)
            {
                MessageBox.Show("Chon cong COM va Baudrate", "UART", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }

            int baud;
            if (!int.TryParse(_comboBaud.SelectedItem as string, out baud) || baud <= 0) baud = 115200;

            try
            {
                _serial.PortName = item.PortName;
                _serial.BaudRate = baud;
                _serial.Open();
                _serial.DiscardInBuffer();
                _serial.DiscardOutBuffer();

                _lblPortStatus.Text = "Connected (" + item.PortName + ")";
                _lblPortStatus.ForeColor = Color.FromArgb(0, 128, 0);
                _btnOpen.Text = "Close Port";
                _btnOpen.BackColor = Color.FromArgb(190, 40, 40);
                LogMessage(string.Format(CultureInfo.InvariantCulture, "UART: KET NOI THANH CONG - {0} | Baud: {1} | 8-N-1", item.FriendlyName, baud));
            }
            catch (Exception ex)
            {
                _lblPortStatus.Text = "Open Failed";
                _lblPortStatus.ForeColor = Color.FromArgb(180, 30, 30);
                LogMessage("UART: MO CONG " + item.PortName + " THAT BAI - " + ex.Message);
                MessageBox.Show("Khong the mo cong " + item.PortName + ":\n" + ex.Message, "UART Error", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        private void CloseSerialSafe()
        {
            _waitingAck = false;
            _m1Running = false;
            _m2Running = false;
            _pendingTunFetchMotorId = 0;
            _ackTimer.Stop();
            _incompleteTimer.Stop();
            _autoTunFetchTimer.Stop();
            _streamBuf.Clear();

            try
            {
                if (_serial.IsOpen) _serial.Close();
            }
            catch
            {
                // Ignore
            }

            if (IsHandleCreated)
            {
                _lblPortStatus.Text = "Disconnected";
                _lblPortStatus.ForeColor = Color.FromArgb(150, 40, 40);
                _btnOpen.Text = "Open Port";
                _btnOpen.BackColor = Color.FromArgb(0, 120, 212);
                LogMessage("UART: DA NGAT KET NOI UART");
            }
        }

        private void Serial_DataReceived(object sender, SerialDataReceivedEventArgs e)
        {
            try
            {
                int n = _serial.BytesToRead;
                if (n <= 0) return;
                byte[] buf = new byte[n];
                int read = _serial.Read(buf, 0, n);
                if (read > 0 && IsHandleCreated && !IsDisposed)
                {
                    byte[] copy = buf;
                    if (read != n)
                    {
                        copy = new byte[read];
                        Buffer.BlockCopy(buf, 0, copy, 0, read);
                    }
                    BeginInvoke((Action)(() => ProcessIncomingBytes(copy)));
                }
            }
            catch
            {
                // Ignore
            }
        }

        internal static byte[] EncodeSpidPayload(double dKp, double dKi, double dKd) // mã hóa Kp/Ki/Kd, PPR/Gear/RPM Max, Vmax/Acc/Time/Period thành payload 8 byte
        {
            byte[] data = new byte[8];
            dKp = Math.Max(0.0, Math.Min(255.9, dKp));
            dKi = Math.Max(0.0, Math.Min(255.9, dKi));
            dKd = Math.Max(0.0, Math.Min(255.999, dKd));

            int kpInt = (int)Math.Floor(dKp);
            int kpFrac = (int)Math.Round((dKp - kpInt) * 10.0);
            if (kpFrac >= 10) { kpInt++; kpFrac = 0; }

            int kiInt = (int)Math.Floor(dKi);
            int kiFrac = (int)Math.Round((dKi - kiInt) * 10.0);
            if (kiFrac >= 10) { kiInt++; kiFrac = 0; }

            int kdInt = (int)Math.Floor(dKd);
            double kdRem = dKd - kdInt;
            byte kdExp = 3;
            int kdFrac = (int)Math.Round(kdRem * 1000.0);
            if (kdFrac >= 1000) { kdInt++; kdFrac = 0; }
            if (kdFrac > 255)
            {
                kdExp = 2;
                kdFrac = (int)Math.Round(kdRem * 100.0);
                if (kdFrac > 255)
                {
                    kdExp = 1;
                    kdFrac = (int)Math.Round(kdRem * 10.0);
                }
            }

            data[0] = (byte)kpInt;
            data[1] = (byte)kpFrac;
            data[2] = (byte)kiInt;
            data[3] = (byte)kiFrac;
            data[4] = (byte)kdInt;
            data[5] = (byte)kdFrac;
            data[6] = kdExp;
            data[7] = 0;
            return data;
        }

        internal static byte[] EncodeMsetPayload(ushort ppr, ushort gearRatioX10, ushort rpmMax)
        {
            byte[] data = new byte[8];
            data[0] = (byte)(ppr >> 8);
            data[1] = (byte)(ppr & 0xFF);
            data[2] = (byte)(gearRatioX10 >> 8);
            data[3] = (byte)(gearRatioX10 & 0xFF);
            data[4] = (byte)(rpmMax >> 8);
            data[5] = (byte)(rpmMax & 0xFF);
            return data;
        }

        internal static byte[] EncodeCsetPayload(ushort vMax, ushort param1, ushort param2Ds)
        {
            byte[] data = new byte[8];
            data[2] = (byte)(param1 >> 8);
            data[3] = (byte)(param1 & 0xFF);
            data[4] = (byte)(vMax >> 8);
            data[5] = (byte)(vMax & 0xFF);
            data[6] = (byte)(param2Ds >> 8);
            data[7] = (byte)(param2Ds & 0xFF);
            return data;
        }

        internal static byte[] BuildFrame(byte motorId, string cmd, byte[] data, bool isSyn, byte opt1, byte opt2)
        {
            byte[] frame = new byte[FRAME_LEN];
            frame[0] = FRAME_STX;
            byte[] cmdBytes = Encoding.ASCII.GetBytes(cmd.PadRight(4).Substring(0, 4));
            Buffer.BlockCopy(cmdBytes, 0, frame, 1, 4);
            frame[5] = motorId;
            frame[6] = opt1;
            frame[7] = opt2;
            if (data != null)
            {
                Buffer.BlockCopy(data, 0, frame, 8, Math.Min(8, data.Length));
            }
            frame[16] = isSyn ? FRAME_SYN : FRAME_ACK;
            frame[17] = FRAME_ETX;
            return frame;
        }

        private bool SendFrame(byte motorId, string cmd, byte[] data, bool isSyn, byte opt1, byte opt2)
        {
            _lastSentMotorId = motorId;
            byte[] frame = BuildFrame(motorId, cmd, data, isSyn, opt1, opt2);
            string desc = string.Format(CultureInfo.InvariantCulture, "Motor {0} - CMD: {1}", motorId, cmd);

            if (!_serial.IsOpen)
            {
                LogFrame("Frame 18B (Chua mo COM)", frame, desc);
                MessageBox.Show("Chua ket noi cong UART", "UART", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return false;
            }

            Buffer.BlockCopy(frame, 0, _lastSentFrame, 0, FRAME_LEN);
            _hasSentFrame = true;
            LogFrame("TX -> STM32", frame, desc);

            try
            {
                _serial.Write(frame, 0, FRAME_LEN);
            }
            catch (Exception ex)
            {
                LogMessage("UART: Loi gui frame 18 bytes - " + ex.Message);
                return false;
            }

            _waitingAck = true;
            _lastSentCmd = cmd;
            _ackTimer.Stop();
            _ackTimer.Start();
            return true;
        }

        private void HandleSetMotorSpecs(MotorState motor, MotorUiControls ui)
        {
            int ppr, rpmMax;
            double gear;
            if (!int.TryParse(ui.TxtPpr.Text.Trim(), out ppr) || ppr <= 0 || ppr > 10000 ||
                !TryParseDouble(ui.TxtGear.Text, out gear) || gear <= 0.0 || gear > 6553.5 ||
                !int.TryParse(ui.TxtRpmMax.Text.Trim(), out rpmMax) || rpmMax <= 0 || rpmMax > 65535)
            {
                MessageBox.Show("Thong so dong co khong hop le (PPR: 1..10000, Gear: 0.1..6553.5, RPM Max: 1..65535)",
                    "Input Error", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }

            ushort gearX10 = (ushort)Math.Max(1, (int)Math.Round(gear * 10.0));
            motor.EncPpr = (ushort)ppr;
            motor.GearRatio = gearX10 / 10.0;
            motor.RpmMax = (ushort)rpmMax;

            byte[] data = EncodeMsetPayload((ushort)ppr, gearX10, (ushort)rpmMax);
            if (!SendFrame(motor.MotorId, "MSET", data, true, 4, 0)) return;
            ui.LblMotorStatus.Text = "Da gui MSET...";
        }

        private void HandleSendPid(MotorState motor, MotorUiControls ui)
        {
            double kp, ki, kd;
            if (!TryParseDouble(ui.TxtKp.Text, out kp) ||
                !TryParseDouble(ui.TxtKi.Text, out ki) ||
                !TryParseDouble(ui.TxtKd.Text, out kd))
            {
                MessageBox.Show("Gia tri PID khong hop le", "Input Error", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }

            byte[] data = EncodeSpidPayload(kp, ki, kd);
            if (!SendFrame(motor.MotorId, "SPID", data, true, 0, 0)) return;
            ui.LblPidStatus.Text = "Da gui SPID...";
        }

        private void HandleTuning(MotorState motor, MotorUiControls ui)
        {
            int tunVel;
            if (!int.TryParse(ui.TxtTunVel.Text.Trim(), out tunVel) || tunVel <= 0 || tunVel > motor.RpmMax)
            {
                MessageBox.Show("Step Vel phai nam trong [1 .. " + motor.RpmMax + " RPM] (theo RPM Max da cai)",
                    "Input Error", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }

            byte dir = (byte)(ui.CmbDir.SelectedIndex == 1 ? 1 : 0);
            if (motor.MotorId == 1) _m1Running = false; else _m2Running = false;

            motor.ProfileType = 0;
            motor.VelRef = tunVel;
            motor.Dir = dir;
            motor.TimePts.Clear();
            motor.VelPts.Clear();
            motor.RefPts.Clear();

            byte[] data = EncodeCsetPayload((ushort)tunVel, 0, 0);
            if (!SendFrame(motor.MotorId, "CTUN", data, true, dir, 0)) return;
            ui.LblPidStatus.Text = "Step Tuning (" + tunVel + " RPM)...";

            if (_chkAutoGraph.Checked)
            {
                _pendingTunFetchMotorId = motor.MotorId;
                _autoTunFetchTimer.Stop();
                _autoTunFetchTimer.Start();
            }
        }

        private void HandleGetPid(MotorState motor, MotorUiControls ui)
        {
            _suppressBurstHex = false;
            if (!SendFrame(motor.MotorId, "GPID", new byte[8], true, 0, 0)) return;
            ui.LblPidStatus.Text = "Dang tai Step Response...";
        }

        private bool HandleSetProfile(MotorState motor, MotorUiControls ui, bool forceZero)
        {
            byte profile = (byte)ui.CmbProfile.SelectedIndex;
            byte dir = (byte)(ui.CmbDir.SelectedIndex == 1 ? 1 : 0);
            ushort vMax = 0;
            ushort param1 = 0;
            ushort param2Ds = 0;

            if (!forceZero)
            {
                int v;
                if (!int.TryParse(ui.TxtVel.Text.Trim(), out v) || v < 0 || v > motor.RpmMax)
                {
                    MessageBox.Show("Van toc dat phai nam trong [0 .. " + motor.RpmMax + " RPM] (theo RPM Max da cai)",
                        "Input Error", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return false;
                }
                vMax = (ushort)v;

                if (profile == 1) // Trapezoid: Param1=Acc (RPM/s), Param2=Time (s)
                {
                    int acc;
                    double durSec;
                    if (!int.TryParse(ui.TxtParam1.Text.Trim(), out acc) || acc <= 0 || acc > 65535 ||
                        !TryParseDouble(ui.TxtParam2.Text, out durSec) || durSec < 0.5 || durSec > 60.0)
                    {
                        MessageBox.Show("Thong so Hinh thang: Acc > 0 va Time trong [0.5 .. 60.0] giay", "Input Error", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                        return false;
                    }
                    param1 = (ushort)acc;
                    param2Ds = (ushort)Math.Round(durSec * 10.0);
                    motor.Param1 = acc;
                    motor.Param2Sec = durSec;
                }
                else if (profile == 2) // Sine: Param1=Vmin (RPM), Param2=Period (s)
                {
                    int vMin;
                    double perSec;
                    if (!int.TryParse(ui.TxtParam1.Text.Trim(), out vMin) || vMin < 0 || vMin > vMax ||
                        !TryParseDouble(ui.TxtParam2.Text, out perSec) || perSec < 0.5 || perSec > 60.0)
                    {
                        MessageBox.Show("Thong so Hinh sine: 0 <= Vmin <= Vmax va Period trong [0.5 .. 60.0] giay", "Input Error", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                        return false;
                    }
                    param1 = (ushort)vMin;
                    param2Ds = (ushort)Math.Round(perSec * 10.0);
                    motor.Param1 = vMin;
                    motor.Param2Sec = perSec;
                }
            }
            else
            {
                if (motor.MotorId == 1) _m1Running = false; else _m2Running = false;
            }

            motor.ProfileType = profile;
            motor.VelRef = vMax;
            motor.Dir = dir;

            byte[] data = EncodeCsetPayload(vMax, param1, param2Ds);
            if (!SendFrame(motor.MotorId, "CSET", data, true, dir, profile)) return false;

            if (forceZero)
            {
                ui.LblOpStatus.Text = "Da gui Stop (0)";
            }
            else
            {
                PreviewProfileOnGraph(motor, ui);
                string profName = (profile == 1) ? "Hinh thang" : ((profile == 2) ? "Hinh sine" : "Const");
                ui.LblOpStatus.Text = profName + " V=" + vMax + (dir == 1 ? " CCW" : " CW");
            }
            return true;
        }

        private void HandleRun(MotorState motor, MotorUiControls ui)
        {
            if (!SendFrame(motor.MotorId, "CRUN", new byte[8], true, motor.Dir, motor.ProfileType)) return;
            if (motor.MotorId == 1) _m1Running = (motor.VelRef > 0);
            else _m2Running = (motor.VelRef > 0);
            ui.LblOpStatus.Text = "Dang chay...";
        }

        private void HandleGetRms(MotorState motor, MotorUiControls ui)
        {
            _suppressBurstHex = false;
            if (!SendFrame(motor.MotorId, "GRMS", new byte[8], true, 0, 0)) return;
            ui.LblOpStatus.Text = "Dang tai do thi...";
        }

        private void AutoTunFetchTimer_Tick(object sender, EventArgs e)
        {
            _autoTunFetchTimer.Stop();
            byte id = _pendingTunFetchMotorId;
            _pendingTunFetchMotorId = 0;
            if (!_serial.IsOpen || !_chkAutoGraph.Checked || _waitingAck || (id != 1 && id != 2))
                return;

            MotorState m = (id == 2) ? _m2 : _m1;
            MotorUiControls ui = (id == 2) ? _uiM2 : _uiM1;
            HandleGetPid(m, ui);
        }

        private void AutoPollTimer_Tick(object sender, EventArgs e)
        {
            if (!_serial.IsOpen || !_chkAutoGraph.Checked || _waitingAck)
                return;

            byte targetId = 0;
            if (_m1Running && _m2Running)
            {
                targetId = (_nextPollMotorId == 1) ? (byte)1 : (byte)2;
                _nextPollMotorId = (targetId == 1) ? (byte)2 : (byte)1;
            }
            else if (_m1Running)
            {
                targetId = 1;
            }
            else if (_m2Running)
            {
                targetId = 2;
            }

            if (targetId != 0)
            {
                _suppressBurstHex = true;
                byte[] frame = BuildFrame(targetId, "GRMS", new byte[8], true, 0, 0);
                _lastSentMotorId = targetId;
                Buffer.BlockCopy(frame, 0, _lastSentFrame, 0, FRAME_LEN);
                _hasSentFrame = true;
                try
                {
                    _serial.Write(frame, 0, FRAME_LEN);
                    _waitingAck = true;
                    _lastSentCmd = "GRMS";
                    _ackTimer.Stop();
                    _ackTimer.Start();
                }
                catch
                {
                    // Ignore transient error
                }
            }
        }

        private void AckTimer_Tick(object sender, EventArgs e)
        {
            _ackTimer.Stop();
            if (!_waitingAck) return;
            _waitingAck = false;

            if (_streamBuf.Count > 0 && _streamBuf.Count < FRAME_LEN)
            {
                LogMessage(string.Format(CultureInfo.InvariantCulture,
                    "STM32 tra ve thieu byte ({0}/18 bytes)", _streamBuf.Count));
                LogFrame("RX <- STM32 (THIEU BYTE)", _streamBuf.ToArray(), string.Empty);
                _streamBuf.Clear();
            }
            else
            {
                LogMessage(string.Format(CultureInfo.InvariantCulture,
                    "STM32 chua nhan hoac khong phan hoi frame 18 bytes (CMD: {0}, Motor {1})", _lastSentCmd, _lastSentMotorId));
            }
        }

        private void IncompleteTimer_Tick(object sender, EventArgs e)
        {
            _incompleteTimer.Stop();
            if (_streamBuf.Count > 0 && _streamBuf.Count < FRAME_LEN)
            {
                LogMessage(string.Format(CultureInfo.InvariantCulture,
                    "Du lieu RX chua du 18 bytes ({0}/18 bytes)", _streamBuf.Count));
                _streamBuf.Clear();
            }
        }

        private void ProcessIncomingBytes(byte[] data)
        {
            _incompleteTimer.Stop();
            _streamBuf.AddRange(data);

            StringBuilder logBatch = new StringBuilder();
            bool needRepaintM1 = false;
            bool needRepaintM2 = false;

            while (_streamBuf.Count >= FRAME_LEN)
            {
                if (_streamBuf[0] != FRAME_STX || _streamBuf[FRAME_LEN - 1] != FRAME_ETX)
                {
                    if (_waitingAck)
                    {
                        _ackTimer.Stop();
                        _waitingAck = false;
                    }
                    _streamBuf.RemoveAt(0);
                    while (_streamBuf.Count > 0 && _streamBuf[0] != FRAME_STX)
                    {
                        _streamBuf.RemoveAt(0);
                    }
                    continue;
                }

                byte[] packet = _streamBuf.GetRange(0, FRAME_LEN).ToArray();
                _streamBuf.RemoveRange(0, FRAME_LEN);

                if (_waitingAck)
                {
                    _ackTimer.Stop();
                    _waitingAck = false;
                }

                string cmd = Encoding.ASCII.GetString(packet, 1, 4);
                byte motorId = packet[5];
                if (motorId != 1 && motorId != 2) motorId = _lastSentMotorId;

                MotorState motor = (motorId == 2) ? _m2 : _m1;
                MotorUiControls ui = (motorId == 2) ? _uiM2 : _uiM1;
                byte ackByte = packet[16];

                if (!_suppressBurstHex || (cmd != "GPID" && cmd != "GRMS"))
                {
                    AppendLogLine(logBatch, FormatFrameLine("RX <- STM32", packet,
                        string.Format(CultureInfo.InvariantCulture, "Motor {0} - CMD: {1}", motorId, cmd)));
                }

                if (ackByte == FRAME_NAK)
                {
                    AppendLogLine(logBatch, "STM32 bao loi nhan du lieu (NAK 0x15)");
                    continue;
                }

                if ((cmd == "MSET" || cmd == "SPID" || cmd == "CSET" || cmd == "CRUN" || cmd == "CTUN") && _hasSentFrame)
                {
                    bool match = (cmd == _lastSentCmd) && (ackByte == FRAME_SYN || ackByte == FRAME_ACK);
                    for (int i = 0; i < 16 && match; i++)
                    {
                        if (packet[i] != _lastSentFrame[i]) match = false;
                    }
                    if (!match)
                    {
                        AppendLogLine(logBatch, "Canh bao: Frame 18 bytes STM32 tra ve khong khop frame PC da gui");
                        continue;
                    }
                }

                if (cmd == "MSET")
                {
                    ushort rxPpr = (ushort)((packet[8] << 8) | packet[9]);
                    ushort rxGearX10 = (ushort)((packet[10] << 8) | packet[11]);
                    ushort rxRpmMax = (ushort)((packet[12] << 8) | packet[13]);
                    motor.EncPpr = rxPpr;
                    motor.GearRatio = rxGearX10 / 10.0;
                    motor.RpmMax = rxRpmMax;
                    string status = string.Format(CultureInfo.InvariantCulture,
                        "OK: {0}PPR, 1:{1:0.#}, Max={2}", rxPpr, rxGearX10 / 10.0, rxRpmMax);
                    ui.LblMotorStatus.Text = status;
                    AppendLogLine(logBatch, string.Format(CultureInfo.InvariantCulture, "STM32 M{0} MSET -> {1}", motorId, status));
                }
                else if (cmd == "SPID")
                {
                    double power = Math.Pow(10.0, packet[14]);
                    if (power <= 0) power = 1.0;
                    double rxKp = packet[8] + packet[9] / 10.0;
                    double rxKi = packet[10] + packet[11] / 10.0;
                    double rxKd = packet[12] + packet[13] / power;
                    string status = string.Format(CultureInfo.InvariantCulture,
                        "OK: Kp={0:0.#}, Ki={1:0.#}, Kd={2:0.###}", rxKp, rxKi, rxKd);
                    ui.LblPidStatus.Text = status;
                    AppendLogLine(logBatch, string.Format(CultureInfo.InvariantCulture, "STM32 M{0} SPID -> {1}", motorId, status));
                }
                else if (cmd == "CSET")
                {
                    ushort rxVel = (ushort)((packet[12] << 8) | packet[13]);
                    ui.LblOpStatus.Text = (rxVel == 0) ? "Stopped" : ("Set Ref=" + rxVel + " OK");
                    AppendLogLine(logBatch, string.Format(CultureInfo.InvariantCulture, "STM32 M{0} CSET Ref={1} -> OK", motorId, rxVel));
                }
                else if (cmd == "CRUN")
                {
                    ui.LblOpStatus.Text = "Running";
                    AppendLogLine(logBatch, string.Format(CultureInfo.InvariantCulture, "STM32 M{0} CRUN -> Running", motorId));
                }
                else if (cmd == "CTUN")
                {
                    ui.LblPidStatus.Text = "Step Tuning 5s...";
                    AppendLogLine(logBatch, string.Format(CultureInfo.InvariantCulture, "STM32 M{0} CTUN -> Step Tuning", motorId));
                }
                else if (cmd == "GPID")
                {
                    ushort nRef = (ushort)((packet[6] << 8) | packet[7]);
                    ushort nTotal = (ushort)((packet[8] << 8) | packet[9]);
                    ushort nIndex = (ushort)((packet[10] << 8) | packet[11]);
                    ushort nVal = (ushort)((packet[14] << 8) | packet[15]);

                    if (nIndex == 0)
                    {
                        motor.TimePts.Clear();
                        motor.VelPts.Clear();
                        motor.RefPts.Clear();
                    }

                    if (nIndex < MAX_GRAPH_POINTS)
                    {
                        double ptRef = (nRef > 0) ? (double)nRef : motor.VelRef;
                        while (motor.TimePts.Count <= nIndex)
                        {
                            motor.TimePts.Add(motor.TimePts.Count * 0.05);
                            motor.VelPts.Add(0.0);
                            motor.RefPts.Add(ptRef);
                        }
                        motor.TimePts[nIndex] = nIndex * 0.05;
                        motor.VelPts[nIndex] = nVal;
                        motor.RefPts[nIndex] = ptRef;
                        motor.LatestVel = nVal;
                        ui.LblActualVel.Text = nVal.ToString(CultureInfo.InvariantCulture) + " RPM";
                    }

                    if (nIndex + 1 >= nTotal || nIndex >= MAX_GRAPH_POINTS - 1)
                    {
                        if (motorId == 2) needRepaintM2 = true; else needRepaintM1 = true;
                        ui.LblPidStatus.Text = "Step Done (" + nTotal + " pts)";
                        AppendLogLine(logBatch, string.Format(CultureInfo.InvariantCulture,
                            "GPID M{0}: Da nhan du {1} diem Step Response", motorId, nTotal));
                    }
                }
                else if (cmd == "GRMS")
                {
                    short nRef = unchecked((short)((packet[6] << 8) | packet[7]));
                    ushort nTotal = (ushort)((packet[8] << 8) | packet[9]);
                    ushort nIndex = (ushort)((packet[10] << 8) | packet[11]);
                    ushort nRms = (ushort)((packet[12] << 8) | packet[13]);
                    short nVel = unchecked((short)((packet[14] << 8) | packet[15]));
                    double dt = (motor.ProfileType != 0 && motor.Param2Sec > 30.0) ? 0.10 : 0.05;

                    if (nIndex == 0)
                    {
                        motor.TimePts.Clear();
                        motor.VelPts.Clear();
                        motor.RefPts.Clear();
                    }

                    motor.RmsValue = nRms;
                    ui.LblRms.Text = nRms.ToString(CultureInfo.InvariantCulture);

                    if (nIndex < MAX_GRAPH_POINTS)
                    {
                        double ptRef = (nRef != 0 || motor.ProfileType != 0) ? (double)nRef : motor.VelRef;
                        while (motor.TimePts.Count <= nIndex)
                        {
                            motor.TimePts.Add(motor.TimePts.Count * dt);
                            motor.VelPts.Add(0.0);
                            motor.RefPts.Add(ptRef);
                        }
                        motor.TimePts[nIndex] = nIndex * dt;
                        motor.VelPts[nIndex] = nVel;
                        motor.RefPts[nIndex] = ptRef;
                        motor.LatestVel = nVel;
                        ui.LblActualVel.Text = nVel.ToString(CultureInfo.InvariantCulture) + " RPM";
                    }

                    if (nIndex + 1 >= nTotal || nIndex >= MAX_GRAPH_POINTS - 1)
                    {
                        if (motorId == 2) needRepaintM2 = true; else needRepaintM1 = true;

                        // Stop auto-poll once finite trapezoid profile has finished
                        if (motor.ProfileType == 1 && (nTotal * dt) >= (motor.Param2Sec - 0.15) && nRef == 0)
                        {
                            if (motorId == 1) _m1Running = false; else _m2Running = false;
                            ui.LblOpStatus.Text = "Done (" + nTotal + " pts)";
                        }
                        else
                        {
                            ui.LblOpStatus.Text = "Tracking (" + nTotal + " pts)";
                        }

                        if (!_suppressBurstHex)
                        {
                            AppendLogLine(logBatch, string.Format(CultureInfo.InvariantCulture,
                                "GRMS M{0}: Nhan du {1} diem. RMS={2}, Vel={3} RPM", motorId, nTotal, nRms, nVel));
                        }
                    }
                }
                else if (cmd == "BOOT")
                {
                    AppendLogLine(logBatch, "STM32: Da khoi dong va san sang nhan lenh (115200 bps OK)!");
                }
                else
                {
                    AppendLogLine(logBatch, "Frame 18 bytes STM32 gui lai sai CMD: " + cmd);
                }
            }

            if (logBatch.Length > 0) FlushLogBatch(logBatch.ToString());
            if (needRepaintM1) { _uiM1.Graph.Invalidate(); _uiM1.Graph.Update(); }
            if (needRepaintM2) { _uiM2.Graph.Invalidate(); _uiM2.Graph.Update(); }

            if (_streamBuf.Count > 0 && !_waitingAck) _incompleteTimer.Start();
        }

        private static bool TryParseDouble(string text, out double value)
        {
            return double.TryParse(text.Trim().Replace(',', '.'), NumberStyles.Float, CultureInfo.InvariantCulture, out value);
        }

        private static string FormatFrameLine(string prefix, byte[] frame, string desc)
        {
            StringBuilder hex = new StringBuilder(frame.Length * 3);
            for (int i = 0; i < frame.Length; i++)
            {
                hex.AppendFormat(CultureInfo.InvariantCulture, "{0:X2} ", frame[i]);
            }
            return string.IsNullOrEmpty(desc)
                ? string.Format(CultureInfo.InvariantCulture, "{0} [{1}B]: {2}", prefix, frame.Length, hex)
                : string.Format(CultureInfo.InvariantCulture, "{0} [{1}B]: {2}({3})", prefix, frame.Length, hex, desc);
        }

        private static void AppendLogLine(StringBuilder sb, string msg)
        {
            sb.Append('[').Append(DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture)).Append("] ")
              .Append(msg).Append(Environment.NewLine);
        }

        private void LogFrame(string prefix, byte[] frame, string desc)
        {
            LogMessage(FormatFrameLine(prefix, frame, desc));
        }

        private void LogMessage(string msg)
        {
            FlushLogBatch("[" + DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture) + "] " + msg + Environment.NewLine);
        }

        private void FlushLogBatch(string text)
        {
            if (_txtLog == null || _txtLog.IsDisposed || string.IsNullOrEmpty(text)) return;
            if (_txtLog.TextLength > 32000) _txtLog.Clear();
            _txtLog.AppendText(text);
        }

        internal static bool RunSelfTest()
        {
            byte[] msetData = EncodeMsetPayload(15, 1030, 60);
            byte[] msetFrame = BuildFrame(2, "MSET", msetData, true, 4, 0);
            if (msetFrame.Length != 18 || msetFrame[9] != 15 || msetFrame[10] != 0x04 || msetFrame[11] != 0x06 || msetFrame[13] != 60)
            {
                return false;
            }
            byte[] spid = EncodeSpidPayload(48.0, 65.0, 1.2);
            if (spid[0] != 48 || spid[1] != 0 || spid[2] != 65 || spid[3] != 0 || spid[4] != 1 || spid[5] != 200 || spid[6] != 3)
            {
                return false;
            }
            byte[] trapData = EncodeCsetPayload(50, 50, 60);
            byte[] trapFrame = BuildFrame(2, "CSET", trapData, true, 0, 1);
            if (trapFrame.Length != 18 || trapFrame[7] != 1 || trapFrame[11] != 50 || trapFrame[13] != 50 || trapFrame[15] != 60)
            {
                return false;
            }
            double trapPos = EvalProfilePreview(1, 50.0, 50.0, 12.0, 2.7);
            double trapZero = EvalProfilePreview(1, 50.0, 50.0, 12.0, 6.0);
            double trapNeg = EvalProfilePreview(1, 50.0, 50.0, 12.0, 9.3);
            double sineMid60 = EvalProfilePreview(2, 50.0, 10.0, 60.0, 30.0);
            return Math.Abs(trapPos - 50.0) < 0.01 &&
                   Math.Abs(trapZero - 0.0) < 0.01 &&
                   Math.Abs(trapNeg + 50.0) < 0.01 &&
                   Math.Abs(sineMid60 - 50.0) < 0.01;
        }
    }

    internal static class Program
    {
        [STAThread]
        private static int Main(string[] args)
        {
            if (args != null && args.Length > 0 && args[0] == "--self-test")
            {
                using (MainForm f = new MainForm())
                {
                    bool ok = MainForm.RunSelfTest();
                    Console.WriteLine("SELF_TEST=" + (ok ? "PASS" : "FAIL"));
                    return ok ? 0 : 1;
                }
            }

            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm());
            return 0;
        }
    }
}
