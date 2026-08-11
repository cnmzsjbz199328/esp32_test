import sys, time, serial
from serial.tools import list_ports

port = sys.argv[1] if len(sys.argv) > 1 else "COM11"
secs = float(sys.argv[2]) if len(sys.argv) > 2 else 90.0

for _s in (sys.stdout, sys.stderr):
    try:
        _s.reconfigure(encoding='utf-8', errors='replace')
    except (AttributeError, ValueError):
        pass


# 本板走 ESP32-S3 内置 USB-Serial-JTAG（esptool 报 "USB mode: USB-Serial/JTAG"）。
# 四条约束，前四次抓取各踩中一条：
#  1) HWCDC 只在主机置位 DTR 后才推字节 —— DTR=False 抓到一片空白。
#  2) 复位靠 RTS(EN) 脉冲；复位瞬间 DTR 映射到 IO0，必须为 False 才是正常启动。
#  3) CPU 复位把 USJ 外设一起复位，USB 重新枚举，原句柄失效，读到的永远是 0 字节。
#  4) 复位后**立刻**重开会开在还没被系统摘掉的旧设备节点上 —— open 成功、
#     0.0 秒就「回来了」，随后第一次 read 抛 ClearCommError。所以必须先等它
#     从枚举表里消失，再等它重新出现，才是真的新节点。


def present():
    return any(p.device == port for p in list_ports.comports())


s = serial.Serial(port, 115200, timeout=0.2)
s.setDTR(False)                     # IO0 高 = 正常启动
s.setRTS(True); time.sleep(0.15)    # EN 低，保持复位
s.setRTS(False)                     # 放开复位
s.setDTR(True)                      # 不等重新枚举时，当前句柄也能立刻收启动日志

t0 = time.time()
while present() and time.time() - t0 < 1.0:
    time.sleep(0.05)
if not present():
    s.close()
    sys.stderr.write("[cap] port gone after %.2fs\n" % (time.time() - t0))
    while not present() and time.time() - t0 < 20:
        time.sleep(0.05)
    sys.stderr.write("[cap] port back after %.2fs\n" % (time.time() - t0))
    time.sleep(0.3)                 # 让驱动把新节点挂稳
else:
    sys.stderr.write("[cap] port stayed present; reading current handle\n")

if s.is_open:
    dev = s
else:
    dev = None
    for _ in range(50):
        try:
            dev = serial.Serial(port, 115200, timeout=0.2)
            break
        except Exception:
            time.sleep(0.2)
    if dev is None:
        sys.stderr.write("[cap] could not open\n")
        sys.exit(1)

dev.setDTR(True)                    # 宣告「主机已连接」，HWCDC 才开始吐
dev.setRTS(False)

t1 = time.time()
total = 0
while time.time() - t1 < secs:
    try:
        chunk = dev.read(4096)
    except Exception as e:
        sys.stderr.write("\n[cap] read died: %s\n" % e)
        break
    if chunk:
        total += len(chunk)
        sys.stdout.write(chunk.decode("utf-8", "replace"))
        sys.stdout.flush()
try:
    dev.close()
except Exception:
    pass
sys.stderr.write("\n[cap] %d bytes\n" % total)
