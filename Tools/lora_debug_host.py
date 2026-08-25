# -*- coding: utf-8 -*-
"""
LoRa 环境监测上位机(新版)
==========================
功能:
  - 串口连接(COM/波特率)
  - LED1/LED2/LED3/BUZZER 控制开关(发送 ON/OFF 命令)
  - 传感器状态显示(光强/湿度/温度 + 每路 正常/报警 状态灯)
  - 报警次数显示(温度/湿度/光照)
  - 自动轮询 GET_SENSOR(同步模式:一问一答)
  - 收发日志

固件协议(GET_SENSOR 应答):
  LIGHT:<lux>,HUMI:<rh>,TEMP:<x.x>,TA:<0/1>,HA:<0/1>,LA:<0/1>,TC:<n>,HC:<n>,LC:<n>

依赖: pyserial
运行: python lora_debug_host.py
"""

import queue
import threading
import time
import tkinter as tk
from tkinter import ttk, messagebox

import serial
from serial.tools import list_ports

BAUD_RATES = [9600, 19200, 38400, 57600, 115200]

# 控制开关:名称 -> (ON 命令, OFF 命令)
SWITCHES = [
    ("LED1", "LED1_ON", "LED1_OFF"),
    ("LED2", "LED2_ON", "LED2_OFF"),
    ("LED3", "LED3_ON", "LED3_OFF"),
    ("BUZZER", "BUZZER_ON", "BUZZER_OFF"),
]


class LoraHostApp:
    def __init__(self, root):
        self.root = root
        self.root.title("LoRa 环境监测上位机")
        self.root.geometry("680x640")

        self.ser = None
        self.rx_thread = None
        self.rx_queue = queue.Queue()
        self.polling = False
        self.poll_after_id = None

        # 发送节奏控制
        self.tx_pending = []
        self.tx_busy = False
        self.tx_busy_since = 0.0
        self.last_tx_time = 0.0

        # 开关状态变量:名称 -> BooleanVar(反映当前命令状态,收到应答后确认)
        self.sw_vars = {}
        for name, _on, _off in SWITCHES:
            self.sw_vars[name] = tk.BooleanVar(value=False)

        # 传感器显示变量
        self.var_light = tk.StringVar(value="--")
        self.var_humi = tk.StringVar(value="--")
        self.var_temp = tk.StringVar(value="--")
        self.var_light_time = tk.StringVar(value="--")
        # 报警状态(0正常/1报警)与次数
        self.state_labels = {}   # 状态灯 Label 引用:{'light','humi','temp': Label}
        self.var_cnt_light = tk.StringVar(value="0")
        self.var_cnt_humi = tk.StringVar(value="0")
        self.var_cnt_temp = tk.StringVar(value="0")

        self._build_ui()
        self._refresh_ports()
        self.root.protocol("WM_DELETE_WINDOW", self._on_close)
        self._poll_queue()

    # ------------------------------------------------------------- UI
    def _build_ui(self):
        pad = {"padx": 8, "pady": 4}

        # --- 串口设置 ---
        frm_port = ttk.LabelFrame(self.root, text="串口设置")
        frm_port.pack(fill="x", **pad)

        ttk.Label(frm_port, text="串口:").pack(side="left", padx=(8, 2))
        self.combo_port = ttk.Combobox(frm_port, width=10, state="readonly")
        self.combo_port.pack(side="left")
        ttk.Button(frm_port, text="刷新", width=6,
                   command=self._refresh_ports).pack(side="left", padx=4)
        ttk.Label(frm_port, text="波特率:").pack(side="left", padx=(12, 2))
        self.combo_baud = ttk.Combobox(frm_port, values=BAUD_RATES, width=8,
                                       state="readonly")
        self.combo_baud.current(0)
        self.combo_baud.pack(side="left")
        self.btn_open = ttk.Button(frm_port, text="打开串口", width=10,
                                   command=self._toggle_serial)
        self.btn_open.pack(side="left", padx=8)
        self.lbl_status = ttk.Label(frm_port, text="未打开", foreground="gray")
        self.lbl_status.pack(side="left")

        # --- 设备控制(开关) ---
        frm_ctrl = ttk.LabelFrame(self.root, text="设备控制")
        frm_ctrl.pack(fill="x", **pad)
        for name, on, off in SWITCHES:
            chk = ttk.Checkbutton(
                frm_ctrl, text=name, width=8,
                variable=self.sw_vars[name],
                command=lambda n=name, o=on, f=off: self._on_switch(n, o, f))
            chk.pack(side="left", padx=6, pady=4)

        # --- 传感器状态(含报警状态灯) ---
        frm_sensor = ttk.LabelFrame(self.root, text="传感器状态")
        frm_sensor.pack(fill="x", **pad)

        self._add_sensor_row(frm_sensor, "light", "光强 LIGHT (lux)", self.var_light)
        self._add_sensor_row(frm_sensor, "humi", "湿度 HUMI (%RH)", self.var_humi)
        self._add_sensor_row(frm_sensor, "temp", "温度 TEMP (°C)", self.var_temp)
        ttk.Label(frm_sensor, text="上次更新:", font=("Microsoft YaHei", 9)
                  ).pack(side="left", padx=(20, 2))
        ttk.Label(frm_sensor, textvariable=self.var_light_time,
                  font=("Consolas", 9), foreground="gray").pack(side="left")

        # --- 报警次数 ---
        frm_cnt = ttk.LabelFrame(self.root, text="报警次数")
        frm_cnt.pack(fill="x", **pad)
        ttk.Label(frm_cnt, text="温度:", font=("Microsoft YaHei", 11)
                  ).pack(side="left", padx=(10, 2), pady=4)
        ttk.Label(frm_cnt, textvariable=self.var_cnt_temp,
                  font=("Consolas", 14, "bold")).pack(side="left")
        ttk.Label(frm_cnt, text="    湿度:", font=("Microsoft YaHei", 11)
                  ).pack(side="left", padx=(16, 2))
        ttk.Label(frm_cnt, textvariable=self.var_cnt_humi,
                  font=("Consolas", 14, "bold")).pack(side="left")
        ttk.Label(frm_cnt, text="    光照:", font=("Microsoft YaHei", 11)
                  ).pack(side="left", padx=(16, 2))
        ttk.Label(frm_cnt, textvariable=self.var_cnt_light,
                  font=("Consolas", 14, "bold")).pack(side="left")

        # --- 自动轮询 ---
        frm_poll = ttk.LabelFrame(self.root, text="自动轮询")
        frm_poll.pack(fill="x", **pad)
        self.var_poll = tk.BooleanVar(value=False)
        ttk.Checkbutton(frm_poll, text="启用轮询", variable=self.var_poll,
                        command=self._toggle_poll).pack(side="left", padx=8)
        self.var_sync = tk.BooleanVar(value=True)
        ttk.Checkbutton(frm_poll, text="同步模式(等应答再发下一条)",
                        variable=self.var_sync).pack(side="left", padx=8)
        ttk.Label(frm_poll, text="间隔(ms):").pack(side="left", padx=(12, 2))
        self.var_interval = tk.StringVar(value="1000")
        ttk.Spinbox(frm_poll, from_=100, to=10000, increment=100, width=8,
                    textvariable=self.var_interval).pack(side="left")

        # --- 收发日志 ---
        frm_log = ttk.LabelFrame(self.root, text="收发日志")
        frm_log.pack(fill="both", expand=True, **pad)
        bar = ttk.Frame(frm_log)
        bar.pack(fill="x", padx=2, pady=(2, 0))
        ttk.Button(bar, text="清空日志", width=10,
                   command=self._clear_log).pack(side="right", padx=2, pady=2)
        body = ttk.Frame(frm_log)
        body.pack(fill="both", expand=True)
        self.txt_log = tk.Text(body, height=10, state="disabled",
                               font=("Consolas", 9))
        self.txt_log.pack(side="left", fill="both", expand=True, padx=4, pady=4)
        scroll = ttk.Scrollbar(body, command=self.txt_log.yview)
        scroll.pack(side="right", fill="y")
        self.txt_log.config(yscrollcommand=scroll.set)

    def _add_sensor_row(self, parent, key, label, var_val):
        """每行:标签 | 数值 | 状态灯。状态灯用 tk.Label 以便变色。"""
        frm = ttk.Frame(parent)
        frm.pack(fill="x", padx=6, pady=1)
        ttk.Label(frm, text=label, font=("Microsoft YaHei", 11), width=18,
                  anchor="w").pack(side="left")
        ttk.Label(frm, textvariable=var_val,
                  font=("Consolas", 16, "bold"), width=8, anchor="w"
                  ).pack(side="left")
        lbl = tk.Label(frm, text="--", font=("Microsoft YaHei", 11),
                       width=8, fg="gray")
        lbl.pack(side="left", padx=8)
        self.state_labels[key] = lbl

    # ------------------------------------------------------------- 串口
    def _refresh_ports(self):
        ports = [p.device for p in list_ports.comports()]
        self.combo_port["values"] = ports
        if ports:
            self.combo_port.current(0)

    def _toggle_serial(self):
        if self.ser is None:
            self._open_serial()
        else:
            self._close_serial()

    def _open_serial(self):
        port = self.combo_port.get()
        if not port:
            messagebox.showwarning("提示", "没有可用串口,点“刷新”重试")
            return
        try:
            self.ser = serial.Serial(port=port,
                                     baudrate=int(self.combo_baud.get()),
                                     bytesize=serial.EIGHTBITS,
                                     parity=serial.PARITY_NONE,
                                     stopbits=serial.STOPBITS_ONE,
                                     timeout=0.2)
        except Exception as e:
            messagebox.showerror("打开失败", f"无法打开 {port}:\n{e}")
            self.ser = None
            return
        self.rx_queue = queue.Queue()
        self.rx_thread = threading.Thread(target=self._rx_loop, daemon=True)
        self.rx_thread.start()
        self.btn_open.config(text="关闭串口")
        self.lbl_status.config(text=f"{port} 已打开", foreground="green")
        self._log(f"[系统] 串口 {port} @ {self.combo_baud.get()} 已打开")
        if not self.polling:
            self.var_poll.set(True)
            self._toggle_poll()

    def _close_serial(self):
        if self.polling:
            self._toggle_poll()
        self.tx_pending.clear()
        self.tx_busy = False
        self.tx_busy_since = 0.0
        if self.ser is not None:
            try:
                self.ser.close()
            except Exception:
                pass
            self.ser = None
        self.btn_open.config(text="打开串口")
        self.lbl_status.config(text="未打开", foreground="gray")
        self._log("[系统] 串口已关闭")

    # ------------------------------------------------------------- 收发
    def _rx_loop(self):
        line_buf = bytearray()
        while self.ser is not None and self.ser.is_open:
            try:
                chunk = self.ser.read(256)
            except Exception:
                break
            if not chunk:
                continue
            line_buf.extend(chunk)
            while True:
                idx = line_buf.find(b"\r\n")
                if idx < 0:
                    break
                line = bytes(line_buf[:idx])
                del line_buf[: idx + 2]
                self.rx_queue.put(("rx", line))

    def _poll_queue(self):
        try:
            while True:
                kind, payload = self.rx_queue.get_nowait()
                if kind == "rx":
                    self._show_rx(payload)
        except queue.Empty:
            pass
        if self.tx_busy and (time.monotonic() - self.tx_busy_since) > 2.0:
            self.tx_busy = False
            self.tx_busy_since = 0.0
            self._log("[超时] 2s 未收到应答,放行下一条")
            self._drain_tx()
        self.root.after(50, self._poll_queue)

    # ------------------------------------------------------------- 命令
    def _send_cmd(self, cmd):
        if self.ser is None or not self.ser.is_open:
            messagebox.showwarning("提示", "请先打开串口")
            return
        self.tx_pending.append(cmd)
        self._drain_tx()

    def _drain_tx(self):
        if self.ser is None or not self.ser.is_open:
            return
        if self.tx_busy or not self.tx_pending:
            return
        gap = time.monotonic() - self.last_tx_time
        if gap < 0.05:
            self.root.after(int((0.05 - gap) * 1000) + 1, self._drain_tx)
            return
        cmd = self.tx_pending.pop(0)
        try:
            self.ser.write(cmd.encode("ascii"))
        except Exception as e:
            self._log(f"[错误] 发送失败: {e}")
            return
        self.last_tx_time = time.monotonic()
        self._log(f"[TX] {cmd}")
        if self.var_sync.get():
            self.tx_busy = True
            self.tx_busy_since = time.monotonic()
        else:
            self._drain_tx()

    def _on_switch(self, name, on_cmd, off_cmd):
        """开关切换:勾选发 ON,取消发 OFF。"""
        cmd = on_cmd if self.sw_vars[name].get() else off_cmd
        self._send_cmd(cmd)

    def _toggle_poll(self):
        self.polling = self.var_poll.get()
        if self.polling:
            self._poll_once()
        elif self.poll_after_id is not None:
            self.root.after_cancel(self.poll_after_id)
            self.poll_after_id = None

    def _poll_once(self):
        if not self.polling:
            return
        if self.tx_busy or self.tx_pending:
            self.poll_after_id = self.root.after(200, self._poll_once)
            return
        self._send_cmd("GET_SENSOR")
        try:
            ms = max(100, int(self.var_interval.get()))
        except ValueError:
            ms = 1000
        self.poll_after_id = self.root.after(ms, self._poll_once)

    # ------------------------------------------------------------- 解析
    def _show_rx(self, line):
        try:
            text = line.decode("ascii", errors="replace")
        except Exception:
            text = repr(line)
        self._parse_sensor(text)
        if self.tx_busy:
            self.tx_busy = False
            self.tx_busy_since = 0.0
            self._drain_tx()
        hexs = " ".join(f"{b:02X}" for b in line[:16])
        extra = " ..." if len(line) > 16 else ""
        self._append(f"{time.strftime('%H:%M:%S')}  [RX] {text}   (hex: {hexs}{extra})\n")

    def _parse_sensor(self, text):
        """解析 LIGHT:x,HUMI:x,TEMP:x.x,TA:x,HA:x,LA:x,TC:x,HC:x,LC:x"""
        if not text.startswith("LIGHT:"):
            return
        fields = {}
        for seg in text.split(","):
            if ":" in seg:
                k, v = seg.split(":", 1)
                fields[k.strip()] = v.strip()

        if "LIGHT" in fields and fields["LIGHT"].isdigit():
            self.var_light.set(fields["LIGHT"])
            self.var_light_time.set(time.strftime("%H:%M:%S"))
        if "HUMI" in fields and fields["HUMI"].isdigit():
            self.var_humi.set(fields["HUMI"])
        if "TEMP" in fields:
            try:
                float(fields["TEMP"])
                self.var_temp.set(fields["TEMP"])
            except ValueError:
                pass

        # 报警状态 TA/HA/LA
        if "TA" in fields:
            self._set_state(self.state_labels["temp"], fields["TA"])
        if "HA" in fields:
            self._set_state(self.state_labels["humi"], fields["HA"])
        if "LA" in fields:
            self._set_state(self.state_labels["light"], fields["LA"])
        # 报警次数 TC/HC/LC
        if "TC" in fields and fields["TC"].isdigit():
            self.var_cnt_temp.set(fields["TC"])
        if "HC" in fields and fields["HC"].isdigit():
            self.var_cnt_humi.set(fields["HC"])
        if "LC" in fields and fields["LC"].isdigit():
            self.var_cnt_light.set(fields["LC"])

    @staticmethod
    def _set_state(label, v):
        if v == "1":
            label.config(text="●报警", fg="red")
        else:
            label.config(text="●正常", fg="green")

    # ------------------------------------------------------------- 日志
    def _log(self, text):
        self._append(f"{time.strftime('%H:%M:%S')}  {text}\n")

    def _append(self, text):
        self.txt_log.config(state="normal")
        self.txt_log.insert("end", text)
        self.txt_log.see("end")
        self.txt_log.config(state="disabled")

    def _clear_log(self):
        self.txt_log.config(state="normal")
        self.txt_log.delete("1.0", "end")
        self.txt_log.config(state="disabled")

    def _on_close(self):
        self._close_serial()
        self.root.destroy()


def main():
    root = tk.Tk()
    LoraHostApp(root)
    root.mainloop()


if __name__ == "__main__":
    main()
