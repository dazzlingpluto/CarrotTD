// Wire format and command handling are defined in User/APP/game_bgm_flash.c.
using System;
using System.Diagnostics;
using System.IO;
using System.IO.Ports;
using System.Reflection;
using System.Text;
using System.Threading;

namespace CarrotTD
{
    internal interface ILink
    {
        void Send(byte[] packet);
        int Read(int timeoutMs);
    }

    internal sealed class Uart : ILink, IDisposable
    {
        private readonly SerialPort port;
        public Uart(string name)
        {
            port = new SerialPort(name, 115200, Parity.None, 8, StopBits.One);
            port.DtrEnable = false;
            port.RtsEnable = false;
            port.Handshake = Handshake.None;
            port.WriteTimeout = 5000;
            try { port.Open(); port.DiscardInBuffer(); }
            catch { port.Dispose(); throw; }
        }

        public void Send(byte[] packet) { port.Write(packet, 0, packet.Length); }
        public int Read(int timeoutMs)
        {
            port.ReadTimeout = Math.Max(1, timeoutMs);
            try { return port.ReadByte(); }
            catch (TimeoutException) { return -1; }
        }
        public void Dispose() { port.Dispose(); }
    }

    internal sealed class Pack
    {
        public static readonly Pack Maps = new Pack(true);
        public static readonly Pack Music = new Pack(false);
        public readonly string Name;
        public readonly int Offset; // Relative to W25Q64_BGM_BASE, not the chip base.
        public readonly char VerifyCommand;
        public readonly byte[] Data;

        private Pack(bool maps)
        {
            Name = maps ? "界面和 8 关地图" : "背景音乐";
            Offset = maps ? 0x180000 : 0;
            VerifyCommand = maps ? 'U' : 'V';
            using (Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream(maps ? "UI" : "BGM"))
            {
                if (s == null) throw new InvalidDataException("缺少内置资源。请重新复制工具。");
                using (BinaryReader r = new BinaryReader(s)) Data = r.ReadBytes(checked((int)s.Length));
            }
        }

        public static uint Crc32(byte[] data, int offset, int count)
        {
            uint crc = 0xffffffffu;
            for (int i = offset; i < offset + count; ++i)
            {
                crc ^= data[i];
                for (int n = 0; n < 8; ++n)
                    crc = (crc >> 1) ^ ((crc & 1) != 0 ? 0xedb88320u : 0u);
            }
            return ~crc;
        }

        public void Validate()
        {
            bool maps = VerifyCommand == 'U';
            int header = maps ? 512 : 256;
            int sizePos = maps ? 12 : 16;
            int capacity = maps ? 0x270000 : 0x180000;
            // Firmware rounds erases up to a 4 KiB sector. Both regions are sector-aligned.
            if (Data.Length <= header || Data.Length > capacity ||
                BitConverter.ToUInt32(Data, 0) != (maps ? 0x31304955u : 0x42474d31u) ||
                BitConverter.ToUInt32(Data, 4) != (maps ? 2u : 1u) ||
                BitConverter.ToUInt32(Data, sizePos - 4) != (maps ? 32u : 3u) ||
                (!maps && BitConverter.ToUInt32(Data, 8) != 11025u) ||
                BitConverter.ToUInt32(Data, sizePos) != Data.Length ||
                BitConverter.ToUInt32(Data, sizePos + 4) != Crc32(Data, header, Data.Length - header))
                throw new InvalidDataException("内置资源损坏，已停止操作。请重新复制工具。");

            for (int i = 0; i < (maps ? 32 : 3); ++i)
            {
                int pos = maps ? 20 + 8 * i : 24 + 16 * i;
                long start = BitConverter.ToUInt32(Data, pos);
                long length = BitConverter.ToUInt32(Data, pos + 4);
                if (maps)
                {
                    int w = BitConverter.ToUInt16(Data, pos + 4), h = BitConverter.ToUInt16(Data, pos + 6);
                    if (w != 320 || (h != 240 && h != 216) || start % 256 != 0)
                        throw new InvalidDataException("界面尺寸或地址无效。");
                    length = 512 + w * h;
                }
                if (start < header || length <= 0 || start + length > Data.Length)
                    throw new InvalidDataException("资源索引越界，已停止操作。");
            }
        }

        public override string ToString() { return Name; }
    }

    internal sealed class Uploader
    {
        private const int BlockSize = 2048;
        private static readonly byte[] Trigger = Encoding.ASCII.GetBytes("CBGM_WR!");
        private readonly ILink link;
        private readonly Action<int, string> progress;
        public Uploader(ILink serial, Action<int, string> report) { link = serial; progress = report; }

        // Only standalone responses count. Diagnostic output such as "[UI] CRC OK: ..."
        // is printed before the final protocol response and does not indicate completion.
        private bool WaitLine(string expected, int timeoutMs, bool handshake)
        {
            Stopwatch timer = Stopwatch.StartNew();
            StringBuilder line = new StringBuilder();
            long nextTrigger = 0;
            while (timer.ElapsedMilliseconds < timeoutMs)
            {
                if (handshake && timer.ElapsedMilliseconds >= nextTrigger)
                {
                    link.Send(Trigger);
                    nextTrigger = timer.ElapsedMilliseconds + 350;
                }
                int ms = timeoutMs - (int)timer.ElapsedMilliseconds;
                int ch = link.Read(Math.Max(1, handshake ? Math.Min(150, ms) : ms));
                if (ch < 0) continue;
                if (ch == '\n')
                {
                    string reply = line.ToString().Trim();
                    if (reply == expected) return true;
                    if (!handshake && reply == "ERR") return false;
                    line.Length = 0;
                }
                else if (line.Length < 512) line.Append((char)ch);
            }
            throw new TimeoutException(handshake
                ? "未收到 READY。请确认已进入游戏主界面，选对 CH340 串口，按 RESET 后重试。"
                : "未收到最终校验结果。按 RESET 后可先用“只校验”检查。");
        }

        private static byte[] Command(char cmd)
        {
            return new byte[] { 0xaa, 0x55, (byte)cmd };
        }

        private void Write(Pack pack)
        {
            progress(0, "正在擦除所选资源占用的扇区，请保持连接…");
            using (MemoryStream buf = new MemoryStream())
            using (BinaryWriter w = new BinaryWriter(buf))
            {
                w.Write(Command('E'));
                w.Write(pack.Offset);
                w.Write(pack.Data.Length);
                link.Send(buf.ToArray());
            }
            if (link.Read(60000) != 'K')
                throw new IOException("擦除未确认。请按 RESET 并检查 W25Q64 后重试。");

            int retries = 0, total = pack.Data.Length;
            Stopwatch watch = Stopwatch.StartNew();
            for (int offset = 0; offset < total; offset += BlockSize)
            {
                int count = Math.Min(BlockSize, total - offset);
                byte[] packet;
                using (MemoryStream buf = new MemoryStream())
                using (BinaryWriter w = new BinaryWriter(buf))
                {
                    w.Write(Command('W'));
                    w.Write(pack.Offset + offset);
                    w.Write((ushort)count);
                    w.Write(Pack.Crc32(pack.Data, offset, count));
                    w.Write(pack.Data, offset, count);
                    packet = buf.ToArray();
                }

                for (int attempt = 1; ; ++attempt)
                {
                    link.Send(packet);
                    int ack = link.Read(5000);
                    if (ack == 'K') break;
                    // Replay only a rejected block. With a missing ACK the board's state
                    // is unknown and a late 'K' cannot be associated with a block number.
                    if (ack < 0 || "1345R".IndexOf((char)ack) < 0 || attempt >= 5)
                        throw new IOException(String.Format("写入 0x{0:X6} 失败（{1}）。请按 RESET 后重试。",
                            0x400000 + pack.Offset + offset, ack < 0 ? "超时" : "应答 0x" + ack.ToString("X2")));
                    retries++;
                    Thread.Sleep(100);
                }
                int done = offset + count;
                int eta = (int)Math.Ceiling(watch.Elapsed.TotalSeconds * (total - done) / done);
                progress(done * 99 / total, String.Format("正在写入{0}　{1:F1}%　约剩 {2} 秒　重试 {3} 次",
                    pack.Name, done * 100.0 / total, eta, retries));
            }
        }

        public void Run(Pack pack, bool write)
        {
            if (write) pack.Validate();
            progress(0, "正在连接开发板，等待游戏固件响应…");
            WaitLine("READY", 15000, true);
            if (write) Write(pack);
            progress(write ? 99 : 0, "正在校验板上" + pack.Name + "的完整 CRC32…");
            link.Send(Command(pack.VerifyCommand));
            if (!WaitLine("OK", 45000, false))
            {
                // Failed verification leaves the board in uploader mode until Q or RESET.
                link.Send(Command('Q'));
                throw new InvalidDataException(pack.Name + "缺失或校验失败。请等开发板重启后再写入该资源。");
            }
            progress(100, pack.Name + (write ? "已写入并通过校验。" : "校验通过，未擦写。") + "开发板正在重启。");
        }
    }
}
