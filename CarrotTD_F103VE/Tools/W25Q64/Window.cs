using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.IO;
using System.IO.Ports;
using System.Management;
using System.Reflection;
using System.Windows.Forms;

namespace CarrotTD
{
    internal sealed class Window : Form
    {
        private readonly ComboBox ports = new ComboBox(), packs = new ComboBox();
        private readonly Button refresh = new Button(), check = new Button(), write = new Button();
        private readonly ProgressBar bar = new ProgressBar();
        private readonly BackgroundWorker worker = new BackgroundWorker();
        private readonly Label hint, status;
        private readonly Color navy = Color.FromArgb(15, 46, 72);
        private readonly Color accent = Color.FromArgb(0, 99, 139);
        private readonly Color muted = Color.FromArgb(74, 93, 112);
        private readonly Color paper = Color.FromArgb(238, 244, 248);

        private Label TextLine(Control parent, string value, int x, int y, int w, int h,
                               float size, Color color, bool bold)
        {
            Label label = new Label();
            label.Text = value;
            label.SetBounds(x, y, w, h);
            label.Font = new Font("Microsoft YaHei UI", size, bold ? FontStyle.Bold : FontStyle.Regular);
            label.ForeColor = color;
            label.TextAlign = ContentAlignment.MiddleLeft;
            label.BackColor = Color.Transparent;
            parent.Controls.Add(label);
            return label;
        }

        private void Dropdown(ComboBox list, int y, int w)
        {
            list.DropDownStyle = ComboBoxStyle.DropDownList;
            list.SetBounds(126, y, w, 34);
            list.Font = new Font("Microsoft YaHei UI", 11f);
            Controls.Add(list);
        }

        private void ActionButton(Button btn, string name, int x, int y, int w, int h, bool primary)
        {
            btn.Text = name;
            btn.Font = new Font("Microsoft YaHei UI", 10.5f, FontStyle.Bold);
            btn.ForeColor = primary ? Color.White : accent;
            btn.BackColor = primary ? accent : paper;
            btn.FlatStyle = FlatStyle.Flat;
            btn.FlatAppearance.BorderSize = 0;
            btn.Cursor = Cursors.Hand;
            btn.SetBounds(x, y, w, h);
            Controls.Add(btn);
        }

        public Window()
        {
            AutoScaleMode = AutoScaleMode.None;
            BackColor = Color.White;
            Text = "CarrotTD   W25Q64 资源工具";
            ShowIcon = false;
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.FixedSingle;
            MaximizeBox = false;
            ClientSize = new Size(610, 475);
            Panel top = new Panel { BackColor = navy, Dock = DockStyle.Top, Height = 94 };
            Controls.Add(top);
            PictureBox icon = new PictureBox { SizeMode = PictureBoxSizeMode.Zoom };
            using (Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream("Carrot"))
            using (Image im = Image.FromStream(s)) icon.Image = new Bitmap(im);
            icon.SetBounds(24, 13, 62, 68);
            top.Controls.Add(icon);
            TextLine(top, "CarrotTD  外置存储工具 · 三级塔版", 100, 13, 453, 38, 17, Color.White, true);
            TextLine(top, "W25Q64     /     STM32F103VE     /     USB 串口 115200", 101, 51, 483, 29, 10, Color.FromArgb(185, 221, 232), false);
            TextLine(this, "请先烧录游戏 HEX，关闭串口软件，等开发板进入主菜单。", 26, 106, 560, 36, 10.5f, navy, false);
            TextLine(this, "开发板串口", 26, 155, 98, 33, 10.5f, navy, true);
            Dropdown(ports, 157, 367);
            ports.DropDownWidth = 440;
            ActionButton(refresh, "刷新", 504, 154, 78, 35, false);
            TextLine(this, "资源分区", 26, 211, 98, 34, 10.5f, navy, true);
            Dropdown(packs, 214, 456);
            hint = TextLine(this, "", 124, 250, 460, 30, 9.5f, muted, false);
            status = TextLine(this, "", 26, 287, 558, 49, 10.5f, navy, false);
            bar.SetBounds(28, 345, 554, 10);
            bar.Style = ProgressBarStyle.Continuous;
            Controls.Add(bar);
            ActionButton(check, "只校验", 28, 382, 264, 44, false);
            ActionButton(write, "写入并校验", 308, 382, 274, 44, true);
            write.EnabledChanged += delegate { write.BackColor = write.Enabled ? accent : paper; };
            TextLine(this, "操作结束后开发板会重启。操作期间请勿断电、按复位键或拔线。", 26, 433, 565, 29, 9.5f, muted, false);
            packs.Items.AddRange(new object[] { Pack.Maps, Pack.Music });
            packs.SelectedIndexChanged += delegate {
                Pack p = (Pack)packs.SelectedItem;
                hint.Text = String.Format("0x{0:X8}　{1:N0} 字节　保留{2}",
                    0x400000 + p.Offset, p.Data.Length, p == Pack.Maps ? "背景音乐" : "界面和地图");
                UpdateIdle();
            };
            ports.SelectedIndexChanged += delegate { UpdateIdle(); };
            refresh.Click += delegate { FindPorts(); };
            check.Click += delegate { Start(false); };
            write.Click += delegate { Start(true); };
            packs.SelectedIndex = 0;
            Shown += delegate { FindPorts(); };

            worker.WorkerReportsProgress = true;
            worker.ProgressChanged += delegate(object sender, ProgressChangedEventArgs e) {
                status.Text = (string)e.UserState;
                bar.Value = e.ProgressPercentage;
            };
            worker.DoWork += delegate(object sender, DoWorkEventArgs e) {
                Job job = (Job)e.Argument;
                using (Uart uart = new Uart(job.Port))
                    new Uploader(uart, delegate(int pct, string msg) { worker.ReportProgress(pct, msg); })
                        .Run(job.Pack, job.Write);
            };
            worker.RunWorkerCompleted += delegate(object sender, RunWorkerCompletedEventArgs e) {
                ports.Enabled = packs.Enabled = refresh.Enabled = true;
                check.Enabled = write.Enabled = ports.SelectedIndex >= 0;
                if (e.Error == null)
                {
                    status.ForeColor = Color.FromArgb(0, 112, 81);
                    return;
                }
                status.ForeColor = Color.FromArgb(166, 55, 36);
                string msg = e.Error.Message;
                if (e.Error is UnauthorizedAccessException)
                    msg = "串口被占用或拒绝访问。请关闭 mcuisp 和串口助手后重试。";
                status.Text = "操作未完成。请检查串口和开发板状态。";
                MessageBox.Show(this, msg, "操作未完成", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            };
            FormClosing += delegate(object sender, FormClosingEventArgs e) {
                if (worker.IsBusy && e.CloseReason == CloseReason.UserClosing)
                {
                    e.Cancel = true;
                    MessageBox.Show(this, "正在操作开发板，请等待工具返回结果。", "请保持连接");
                }
            };
        }

        private sealed class Job { public string Port; public Pack Pack; public bool Write; }

        private void Start(bool writing)
        {
            if (ports.SelectedIndex < 0 || worker.IsBusy) return;
            Job job = new Job {
                Port = ports.SelectedItem.ToString().Split(' ')[0],
                Pack = (Pack)packs.SelectedItem, Write = writing
            };
            if (writing)
            {
                string msg = String.Format("将通过 {0} 擦除并重写“{1}”。\n{2}会保留。确定开始吗？",
                    job.Port, job.Pack.Name, job.Pack == Pack.Maps ? "背景音乐" : "界面和地图");
                if (MessageBox.Show(this, msg, "确认写入 W25Q64", MessageBoxButtons.YesNo,
                     MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2) != DialogResult.Yes) return;
            }
            ports.Enabled = packs.Enabled = refresh.Enabled = check.Enabled = write.Enabled = false;
            bar.Value = 0;
            status.ForeColor = navy;
            status.Text = "正在打开 " + job.Port + "…";
            worker.RunWorkerAsync(job);
        }

        private void UpdateIdle()
        {
            bool selected = ports.SelectedIndex >= 0;
            write.Enabled = check.Enabled = selected;
            bar.Value = 0;
            status.ForeColor = muted;
            status.Text = selected ? (packs.SelectedItem == Pack.Maps
                ? "新板或缺少地图时点“写入并校验”。已有上一版资源可只更新 HEX。"
                : "已有音乐可点“只校验”。更新界面时无需写入音乐。")
                : ports.Items.Count == 0 ? "未发现串口。请连接开发板的 USB 转串口接口，然后点击刷新。"
                : "请选择开发板的 CH340 串口，避免选到蓝牙虚拟串口。";
        }

        private void FindPorts()
        {
            ports.Items.Clear();
            Dictionary<string, string> labels = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            try
            {
                using (ManagementObjectSearcher search = new ManagementObjectSearcher(
                    "SELECT Name FROM Win32_PnPEntity WHERE Name LIKE '%(COM%'"))
                using (ManagementObjectCollection devices = search.Get())
                {
                    foreach (ManagementObject entry in devices)
                    {
                        string title = Convert.ToString(entry["Name"]);
                        int start = title.LastIndexOf("(COM", StringComparison.OrdinalIgnoreCase);
                        if (start < 0 || !title.EndsWith(")")) continue;
                        labels[title.Substring(start + 1, title.Length - start - 2)] = title.Substring(0, start).Trim();
                    }
                }
            }
            catch (Exception) { /* WMI is optional. Keep the standard COM list available. */ }
            int matches = 0, best = -1;
            foreach (string name in SerialPort.GetPortNames())
            {
                string label;
                labels.TryGetValue(name, out label);
                int i = ports.Items.Add(name + (String.IsNullOrEmpty(label) ? "" : "    " + label));
                if (label != null && label.IndexOf("CH340", StringComparison.OrdinalIgnoreCase) >= 0)
                { matches++; best = i; }
            }
            ports.SelectedIndex = matches == 1 ? best : -1;
            UpdateIdle();
        }

        [STAThread]
        public static void Main()
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            try { Application.Run(new Window()); }
            catch (Exception err) { MessageBox.Show(err.GetBaseException().Message, "CarrotTD"); }
        }
    }
}
