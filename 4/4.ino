#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <FS.h>
#include <Wire.h>
#include <Adafruit_ADS1X15.h>
#include <DHT.h>  // DHT11库

/**************** 硬件配置 ****************/
Adafruit_ADS1115 ads;     // 4路ADC
const int LED_PIN = D7;   // LED补光
const int PUMP_PIN = D6;  // 灌溉泵
const int DHT_PIN = D3;   // DHT11数据引脚
DHT dht(DHT_PIN, DHT11);  // DHT11温湿度传感器
bool adsReady = false;    // ADC初始化状态
bool dhtReady = false;    // DHT11初始化状态

/**************** 模式控制 ****************/
enum Mode { OFFLINE, ONLINE };
Mode currentMode = OFFLINE;  // 默认离线模式
bool manualLedState = false; // 手动控制时LED状态

/**************** Wi-Fi 配置 ****************/
const char *ssid = "iPhone";
const char *pass = "123456789";
ESP8266WebServer server(80);

/**************** 阈值配置 ****************/
const int SOIL_DRY = 30;    // 土壤<30% → LED亮
const int LIGHT_DARK = 30;  // 光照<30% → LED亮

/**************** 文件管理 ****************/
const size_t MAX_FILE_SIZE = 10240;

/**************** 网页处理 ****************/
void handleRoot() {
  String html = FPSTR(R"html(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>智慧花园监控系统</title>
    <link rel="stylesheet" href="https://cdnjs.cloudflare.com/ajax/libs/font-awesome/6.4.0/css/all.min.css">
    <style>
        * {
            margin: 0;
            padding: 0;
            box-sizing: border-box;
            font-family: 'Segoe UI', 'Microsoft YaHei', sans-serif;
        }
        
        body {
            background: linear-gradient(135deg, #f5f9f5 0%, #e4f2e4 100%);
            color: #2c3e50;
            min-height: 100vh;
            padding: 20px;
        }
        
        .container {
            max-width: 1200px;
            margin: 0 auto;
        }
        
        header {
            text-align: center;
            margin-bottom: 30px;
            padding: 25px;
            background: rgba(255, 255, 255, 0.9);
            border-radius: 18px;
            box-shadow: 0 8px 25px rgba(0, 0, 0, 0.08);
            backdrop-filter: blur(10px);
            border: 1px solid rgba(255, 255, 255, 0.5);
        }
        
        h1 {
            color: #2e7d32;
            margin-bottom: 10px;
            font-size: 2.8rem;
            font-weight: 700;
            text-shadow: 1px 1px 3px rgba(0, 0, 0, 0.1);
        }
        
        .subtitle {
            color: #4caf50;
            font-size: 1.3rem;
            font-weight: 400;
        }
        
        .dashboard {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(300px, 1fr));
            gap: 25px;
            margin-bottom: 35px;
        }
        
        .card {
            background: rgba(255, 255, 255, 0.9);
            border-radius: 18px;
            padding: 28px;
            box-shadow: 0 8px 25px rgba(0, 0, 0, 0.08);
            transition: all 0.3s ease;
            backdrop-filter: blur(10px);
            border: 1px solid rgba(255, 255, 255, 0.5);
        }
        
        .card:hover {
            transform: translateY(-7px);
            box-shadow: 0 12px 30px rgba(0, 0, 0, 0.12);
        }
        
        .card-header {
            display: flex;
            align-items: center;
            margin-bottom: 22px;
            color: #2e7d32;
            padding-bottom: 15px;
            border-bottom: 2px solid rgba(76, 175, 80, 0.2);
        }
        
        .card-header i {
            font-size: 28px;
            margin-right: 15px;
            background: linear-gradient(135deg, #2e7d32, #4caf50);
            -webkit-background-clip: text;
            -webkit-text-fill-color: transparent;
        }
        
        .card-header h2 {
            font-size: 1.7rem;
            font-weight: 600;
        }
        
        .data-item {
            display: flex;
            justify-content: space-between;
            align-items: center;
            margin-bottom: 18px;
            padding: 12px 15px;
            background: rgba(236, 247, 236, 0.5);
            border-radius: 12px;
            transition: all 0.3s ease;
        }
        
        .data-item:hover {
            background: rgba(236, 247, 236, 0.8);
            transform: translateX(5px);
        }
        
        .data-label {
            display: flex;
            align-items: center;
            font-weight: 500;
        }
        
        .data-label i {
            margin-right: 12px;
            color: #2e7d32;
            font-size: 20px;
            width: 30px;
            text-align: center;
        }
        
        .data-value {
            font-weight: 700;
            font-size: 1.4rem;
            color: #2e7d32;
            text-shadow: 1px 1px 2px rgba(0, 0, 0, 0.1);
            padding: 5px 15px;
            background: rgba(255, 255, 255, 0.7);
            border-radius: 10px;
            min-width: 110px;
            text-align: center;
        }
        
        .control-panel {
            background: rgba(255, 255, 255, 0.9);
            border-radius: 18px;
            padding: 28px;
            box-shadow: 0 8px 25px rgba(0, 0, 0, 0.08);
            margin-bottom: 35px;
            backdrop-filter: blur(10px);
            border: 1px solid rgba(255, 255, 255, 0.5);
        }
        
        .control-header {
            display: flex;
            align-items: center;
            margin-bottom: 25px;
            color: #2e7d32;
            padding-bottom: 15px;
            border-bottom: 2px solid rgba(76, 175, 80, 0.2);
        }
        
        .control-header i {
            font-size: 28px;
            margin-right: 15px;
            background: linear-gradient(135deg, #2e7d32, #4caf50);
            -webkit-background-clip: text;
            -webkit-text-fill-color: transparent;
        }
        
        .control-header h2 {
            font-size: 1.7rem;
            font-weight: 600;
        }
        
        .control-content {
            display: flex;
            flex-wrap: wrap;
            gap: 25px;
        }
        
        .control-item {
            flex: 1;
            min-width: 280px;
            padding: 20px;
            background: rgba(236, 247, 236, 0.3);
            border-radius: 15px;
            text-align: center;
        }
        
        .control-title {
            margin-bottom: 20px;
            font-weight: 600;
            font-size: 1.3rem;
            color: #2e7d32;
        }
        
        .btn {
            padding: 14px 30px;
            border: none;
            border-radius: 12px;
            font-size: 1.1rem;
            font-weight: 600;
            cursor: pointer;
            transition: all 0.3s ease;
            display: inline-flex;
            align-items: center;
            justify-content: center;
            box-shadow: 0 5px 15px rgba(0, 0, 0, 0.1);
        }
        
        .btn i {
            margin-right: 10px;
            font-size: 1.2rem;
        }
        
        .btn-primary {
            background: linear-gradient(135deg, #2e7d32, #4caf50);
            color: white;
        }
        
        .btn-primary:hover {
            background: linear-gradient(135deg, #1b5e20, #2e7d32);
            transform: translateY(-3px);
            box-shadow: 0 8px 20px rgba(46, 125, 50, 0.3);
        }
        
        .btn-secondary {
            background: linear-gradient(135deg, #78909c, #b0bec5);
            color: white;
        }
        
        .btn-secondary:hover {
            background: linear-gradient(135deg, #546e7a, #78909c);
            transform: translateY(-3px);
        }
        
        .status {
            margin-top: 20px;
            padding: 15px;
            background: rgba(255, 255, 255, 0.7);
            border-radius: 12px;
        }
        
        .status-indicator {
            display: inline-block;
            width: 16px;
            height: 16px;
            border-radius: 50%;
            margin-right: 10px;
        }
        
        .status-on {
            background: linear-gradient(135deg, #4caf50, #2e7d32);
            box-shadow: 0 0 10px rgba(76, 175, 80, 0.5);
        }
        
        .status-off {
            background: linear-gradient(135deg, #bdbdbd, #9e9e9e);
        }
        
        .status-text {
            font-weight: 500;
            font-size: 1.1rem;
        }
        
        .system-status {
            background: rgba(255, 255, 255, 0.9);
            border-radius: 18px;
            padding: 28px;
            box-shadow: 0 8px 25px rgba(0, 0, 0, 0.08);
            backdrop-filter: blur(10px);
            border: 1px solid rgba(255, 255, 255, 0.5);
        }
        
        .status-item {
            display: flex;
            justify-content: space-between;
            align-items: center;
            margin-bottom: 18px;
            padding: 15px 20px;
            background: rgba(236, 247, 236, 0.3);
            border-radius: 12px;
            transition: all 0.3s ease;
        }
        
        .status-item:hover {
            background: rgba(236, 247, 236, 0.5);
            transform: translateX(5px);
        }
        
        footer {
            text-align: center;
            margin-top: 50px;
            color: #2e7d32;
            font-size: 1rem;
            padding: 20px;
            background: rgba(255, 255, 255, 0.7);
            border-radius: 15px;
            box-shadow: 0 5px 15px rgba(0, 0, 0, 0.08);
        }
        
        @media (max-width: 768px) {
            .dashboard {
                grid-template-columns: 1fr;
            }
            
            h1 {
                font-size: 2.2rem;
            }
            
            .subtitle {
                font-size: 1.1rem;
            }
            
            .card-header h2 {
                font-size: 1.4rem;
            }
            
            .data-value {
                font-size: 1.2rem;
            }
        }
    </style>
</head>
<body>
    <div class="container">
        <header>
            <h1><i class="fas fa-leaf"></i> 智慧花园监控系统</h1>
            <p class="subtitle">实时监测与控制您的花园环境</p>
        </header>
        
        <div class="dashboard">
            <div class="card">
                <div class="card-header">
                    <i class="fas fa-seedling"></i>
                    <h2>土壤监测</h2>
                </div>
                <div class="data-item">
                    <div class="data-label">
                        <i class="fas fa-tint"></i>
                        <span>湿度</span>
                    </div>
                    <div class="data-value" id="soil">-- %</div>
                </div>
            </div>
            
            <div class="card">
                <div class="card-header">
                    <i class="fas fa-sun"></i>
                    <h2>光照监测</h2>
                </div>
                <div class="data-item">
                    <div class="data-label">
                        <i class="fas fa-lightbulb"></i>
                        <span>光照强度</span>
                    </div>
                    <div class="data-value" id="light">-- %</div>
                </div>
            </div>

            <div class="card">
                <div class="card-header">
                    <i class="fas fa-temperature-half"></i>
                    <h2>环境监测</h2>
                </div>
                <div class="data-item">
                    <div class="data-label">
                        <i class="fas fa-thermometer-half"></i>
                        <span>温度</span>
                    </div>
                    <div class="data-value" id="temp">-- °C</div>
                </div>
                <div class="data-item">
                    <div class="data-label">
                        <i class="fas fa-tint"></i>
                        <span>空气湿度</span>
                    </div>
                    <div class="data-value" id="humidity">-- %</div>
                </div>
            </div>
        </div>
        
        <div class="control-panel">
            <div class="control-header">
                <i class="fas fa-sliders-h"></i>
                <h2>设备控制</h2>
            </div>
            <div class="control-content">
                <div class="control-item">
                    <h3 class="control-title">补光系统</h3>
                    <button id="ledBtn" class="btn btn-primary" onclick="toggleLED()">
                        <i class="fas fa-lightbulb"></i> 开启补光
                    </button>
                    <div class="status">
                        <p>
                            <span class="status-indicator status-off" id="led-status-indicator"></span>
                            <span class="status-text">状态: <span id="led-status-text">关闭</span></span>
                        </p>
                    </div>
                </div>
                
                <div class="control-item">
                    <h3 class="control-title">灌溉系统</h3>
                    <button class="btn btn-secondary">
                        <i class="fas fa-tint"></i> 启动灌溉
                    </button>
                    <div class="status">
                        <p>
                            <span class="status-indicator status-off"></span>
                            <span class="status-text">状态: 关闭</span>
                        </p>
                    </div>
                </div>
                
                <div class="control-item">
                    <h3 class="control-title">工作模式</h3>
                    <button id="modeBtn" class="btn btn-secondary" onclick="toggleMode()">
                        <i class="fas fa-sync-alt"></i> 切换至在线模式
                    </button>
                    <div class="status">
                        <p>
                            <span class="status-indicator status-on" id="mode-status-indicator"></span>
                            <span class="status-text">当前模式: <span id="mode-status-text">离线模式</span></span>
                        </p>
                    </div>
                </div>
            </div>
        </div>
        
        <div class="system-status">
            <div class="control-header">
                <i class="fas fa-info-circle"></i>
                <h2>系统状态</h2>
            </div>
            <div class="status-item">
                <span><i class="fas fa-wifi"></i> 连接状态</span>
                <span id="status">正常</span>
            </div>
            <div class="status-item">
                <span><i class="fas fa-clock"></i> 最后更新</span>
                <span id="last-update">--</span>
            </div>
            <div class="status-item">
                <span><i class="fas fa-hourglass-half"></i> 运行时间</span>
                <span id="uptime">--</span>
            </div>
        </div>
        
        <footer>
            <p>智慧花园监控系统 &copy; THU-EE | 截止阀小队开发</p>
        </footer>
    </div>

    <script>
        const ledBtn = document.getElementById('ledBtn');
        const modeBtn = document.getElementById('modeBtn');
        let ledState = false;
        let currentMode = "offline"; // 默认离线模式
        let lastUpdateTime = null;

        function updateData() {
            fetch('data.csv')
                .then(r => {
                    if(!r.ok) throw new Error('数据获取失败');
                    return r.text();
                })
                .then(t => {
                    const lines = t.trim().split('\n');
                    if(lines.length < 2) return;
                    
                    const last = lines[lines.length-1].split(',');
                    document.getElementById("soil").innerText = (last[1] || '--') + ' %';
                    document.getElementById("light").innerText = (100 - last[2] || '--') + ' %';
                    document.getElementById("temp").innerText = (last[3] || '--') + ' °C';
                    document.getElementById("humidity").innerText = (last[4] || '--') + ' %';
                    
                    // 更新最后更新时间
                    lastUpdateTime = new Date();
                    document.getElementById("last-update").innerText = lastUpdateTime.toLocaleTimeString();
                    
                    document.getElementById("status").innerText = "正常";
                })
                .catch(e => {
                    console.error(e);
                    document.getElementById("status").innerText = "数据获取失败";
                });

            // 获取当前LED状态并更新UI
            fetch('/led/status')
                .then(r => r.text())
                .then(status => {
                    ledState = status === "ON";
                    ledBtn.innerHTML = `<i class="fas fa-lightbulb"></i> ${ledState ? '关闭' : '开启'}补光`;
                    document.getElementById("led-status-text").innerText = ledState ? '开启' : '关闭';
                    document.getElementById("led-status-indicator").className = 
                        ledState ? 'status-indicator status-on' : 'status-indicator status-off';
                });

            // 获取当前模式状态并更新UI
            fetch('/mode/status')
                .then(r => r.text())
                .then(mode => {
                    currentMode = mode;
                    modeBtn.innerHTML = `<i class="fas fa-sync-alt"></i> 切换至${currentMode === "offline" ? '在线' : '离线'}模式`;
                    document.getElementById("mode-status-text").innerText = currentMode === "offline" ? '离线模式' : '在线模式';
                    
                    // 在线模式下启用LED按钮，离线模式下禁用
                    ledBtn.disabled = currentMode === "offline";
                    if (currentMode === "offline") {
                        ledBtn.style.opacity = "0.6";
                        ledBtn.style.cursor = "not-allowed";
                    } else {
                        ledBtn.style.opacity = "1";
                        ledBtn.style.cursor = "pointer";
                    }
                });
        }

        function toggleLED() {
            const action = ledState ? 'off' : 'on';
            fetch(`/led/${action}`)
                .then(r => {
                    if(r.ok) {
                        ledState = !ledState;
                        ledBtn.innerHTML = `<i class="fas fa-lightbulb"></i> ${ledState ? '关闭' : '开启'}补光`;
                        document.getElementById("led-status-text").innerText = ledState ? '开启' : '关闭';
                        document.getElementById("led-status-indicator").className = 
                            ledState ? 'status-indicator status-on' : 'status-indicator status-off';
                        document.getElementById("status").innerText = `LED已${ledState ? '开启' : '关闭'}`;
                    }
                })
                .catch(e => {
                    console.error(e);
                    document.getElementById("status").innerText = "控制失败";
                });
        }

        function toggleMode() {
            const newMode = currentMode === "offline" ? "online" : "offline";
            fetch(`/mode/${newMode}`)
                .then(r => {
                    if(r.ok) {
                        currentMode = newMode;
                        modeBtn.innerHTML = `<i class="fas fa-sync-alt"></i> 切换至${currentMode === "offline" ? '在线' : '离线'}模式`;
                        document.getElementById("mode-status-text").innerText = currentMode === "offline" ? '离线模式' : '在线模式';
                        
                        // 在线模式下启用LED按钮，离线模式下禁用
                        ledBtn.disabled = currentMode === "offline";
                        if (currentMode === "offline") {
                            ledBtn.style.opacity = "0.6";
                            ledBtn.style.cursor = "not-allowed";
                        } else {
                            ledBtn.style.opacity = "1";
                            ledBtn.style.cursor = "pointer";
                        }
                        
                        document.getElementById("status").innerText = `已切换至${currentMode === "offline" ? '离线' : '在线'}模式`;
                    }
                })
                .catch(e => {
                    console.error(e);
                    document.getElementById("status").innerText = "模式切换失败";
                });
        }

        // 初始加载
        updateData();
        setInterval(updateData, 2000);
        
        // 更新运行时间
        function updateUptime() {
            const startTime = new Date();
            setInterval(() => {
                const now = new Date();
                const uptime = new Date(now - startTime);
                const hours = uptime.getUTCHours().toString().padStart(2, '0');
                const minutes = uptime.getUTCMinutes().toString().padStart(2, '0');
                const seconds = uptime.getUTCSeconds().toString().padStart(2, '0');
                document.getElementById("uptime").innerText = `${hours}:${minutes}:${seconds}`;
            }, 1000);
        }
        
        updateUptime();
    </script>
</body>
</html>
)html");

  server.send(200, "text/html", html);
}

void sendCSV() {
  File f = SPIFFS.open("/data.csv", "r");
  if (f) {
    server.setContentLength(f.size());
    server.sendHeader("Cache-Control", "no-cache");
    server.streamFile(f, "text/csv");
    f.close();
  } else {
    server.send(404, "text/plain", "No data");
  }
}

/**************** 数据管理 ****************/
void manageFileSize() {
  File f = SPIFFS.open("/data.csv", "r+");
  if (!f) return;

  if (f.size() > MAX_FILE_SIZE) {
    // 滚动删除旧数据
    String temp;
    f.seek(f.size() - MAX_FILE_SIZE / 2, SeekSet);

    // 定位到下一行开始
    while (f.available() && f.read() != '\n')
      ;

    // 读取剩余数据
    while (f.available()) {
      temp += (char)f.read();
    }

    f.close();

    // 重写文件
    f = SPIFFS.open("/data.csv", "w");
    if (f) {
      f.print(temp);
      f.close();
    }
  } else {
    f.close();
  }
}

/**************** 传感器读取 ****************/
bool readSensors(int &soil, int &light, float &temp, float &humidity) {
  // 读取ADC（土壤、光照）
  if (adsReady) {
    int adc0 = ads.readADC_SingleEnded(0);  // 土壤湿度
    int adc1 = ads.readADC_SingleEnded(1);  // 光照强度

    int dryValue = 26370;  // 干燥时的原始值
    int wetValue = 5000;   // 湿润时的原始值

    // 土壤湿度转换（0-100%）
    if (adc0 >= 0 && adc0 <= 30000) {
      soil = constrain(map(adc0, dryValue, wetValue, 0, 100), 0, 100);
    }

    // 光照强度转换（0-100%）
    if (adc1 >= 0 && adc1 <= 30000) {
      light = constrain(map(adc1, 0, 17500, 0, 100), 0, 100);
    }
  }

  // 读取DHT11（温度、湿度）
  if (dhtReady) {
    humidity = dht.readHumidity();  // 空气湿度（%）
    temp = dht.readTemperature();   // 温度（°C）

    // 检查读取是否成功（DHT11可能返回NaN）
    if (isnan(humidity) || isnan(temp)) {
      Serial.println("DHT11读取失败!");
      return false;
    }
  }

  return true;
}

/**************** 数据记录 ****************/
void appendCSV() {
  int soil = -1;
  int light = -1;
  float temp = -1;
  float humidity = -1;

  ESP.wdtFeed();  // 喂狗

  // 读取传感器数据
  readSensors(soil, light, temp, humidity);

  // 根据当前模式控制LED
  if (currentMode == OFFLINE) {
    // 离线模式：由光照阈值控制
    bool ledState = (light < LIGHT_DARK);
    digitalWrite(LED_PIN, ledState ? LOW : HIGH);
    manualLedState = ledState; // 同步状态
  } else {
    // 在线模式：保持手动设置的状态
    digitalWrite(LED_PIN, manualLedState ? LOW : HIGH);
  }

  // 写入CSV文件
  File f = SPIFFS.open("/data.csv", "a");
  if (f) {
    // 格式：时间戳,土壤湿度,光照强度,温度,空气湿度
    f.printf("%lu,%d,%d,%.1f,%.1f\n", millis(), soil, light, temp, humidity);
    f.close();

    // 定期检查文件大小（每分钟）
    static unsigned long lastCheck = 0;
    if (millis() - lastCheck > 60000) {
      manageFileSize();
      lastCheck = millis();
    }
  }
}

/**************** 控制处理 ****************/
void handleLedOn() {
  if (currentMode == ONLINE) { // 只有在线模式下允许手动控制
    manualLedState = true;
    digitalWrite(LED_PIN, LOW);
    server.send(200, "text/plain", "LED ON");
  } else {
    server.send(403, "text/plain", "请切换到在线模式");
  }
}

void handleLedOff() {
  if (currentMode == ONLINE) { // 只有在线模式下允许手动控制
    manualLedState = false;
    digitalWrite(LED_PIN, HIGH);
    server.send(200, "text/plain", "LED OFF");
  } else {
    server.send(403, "text/plain", "请切换到在线模式");
  }
}

void handleLedStatus() {
  server.send(200, "text/plain", digitalRead(LED_PIN) == LOW ? "ON" : "OFF");
}

void handleModeOffline() {
  currentMode = OFFLINE;
  server.send(200, "text/plain", "OFFLINE");
}

void handleModeOnline() {
  currentMode = ONLINE;
  server.send(200, "text/plain", "ONLINE");
}

void handleModeStatus() {
  server.send(200, "text/plain", currentMode == OFFLINE ? "offline" : "online");
}

/**************** 系统状态 ****************/
void systemStatus() {
  String status = "WiFi: ";
  status += (WiFi.status() == WL_CONNECTED) ? "已连接 (" + WiFi.localIP().toString() + ")" : "已断开";

  status += "\n模式: ";
  status += currentMode == OFFLINE ? "离线模式" : "在线模式";

  status += "\n传感器: ";
  status += adsReady ? "ADS1115正常 " : "ADS1115异常 ";
  status += dhtReady ? "DHT11正常" : "DHT11异常";

  status += "\n文件: ";
  File f = SPIFFS.open("/data.csv", "r");
  if (f) {
    status += "存在, ";
    status += f.size();
    status += "字节";
    f.close();
  } else {
    status += "不存在";
  }

  server.send(200, "text/plain", status);
}

/**************** Wi-Fi重连 ****************/
void checkWiFi() {
  static unsigned long lastCheck = 0;

  if (millis() - lastCheck > 30000) {  // 每30秒检查一次
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("WiFi断开,尝试重连...");
      WiFi.disconnect();
      WiFi.begin(ssid, pass);

      // 带超时的等待连接
      unsigned long start = millis();
      while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
        delay(200);
        ESP.wdtFeed();
      }

      if (WiFi.status() == WL_CONNECTED) {
        Serial.print("重新连接成功,IP: ");
        Serial.println(WiFi.localIP());
      } else {
        Serial.println("重连失败");
      }
    }
    lastCheck = millis();
  }
}

/**************** 初始化 ****************/
void setup() {
  // 硬件初始化
  Serial.begin(115200);
  Serial.println("\n启动中...");

  // 引脚初始化
  pinMode(LED_PIN, OUTPUT);
  pinMode(PUMP_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);   // 初始关闭
  digitalWrite(PUMP_PIN, HIGH);  // 初始关闭

  // DHT11初始化
  dht.begin();  // 初始化DHT11
  delay(1000);  // 等待传感器稳定
  dhtReady = true;
  Serial.println("DHT11 初始化完成");

  // 启动看门狗 (6秒超时)
  ESP.wdtDisable();
  ESP.wdtEnable(6000);

  // I2C设备初始化（ADS1115）
  Wire.begin(D2, D1);
  if (ads.begin()) {
    ads.setGain(GAIN_ONE);
    adsReady = true;
    Serial.println("ADS1115 初始化成功");
  } else {
    Serial.println("ADS1115 初始化失败!");
  }

  // 文件系统初始化
  if (!SPIFFS.begin()) {
    Serial.println("SPIFFS格式化...");
    SPIFFS.format();
    SPIFFS.begin();
  }

  // 创建CSV文件头（首次启动时）
  File f = SPIFFS.open("/data.csv", "a");
  if (f.size() == 0) {
    f.println("时间戳,土壤湿度,光照强度,温度,空气湿度");
  }
  f.close();

  // Wi-Fi连接
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, pass);

  Serial.print("连接WiFi...");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start > 20000) {
      Serial.println("超时! 继续启动");
      break;
    }
    delay(500);
    Serial.print(".");
    ESP.wdtFeed();
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("\n已连接,IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\n连接失败,进入离线模式");
  }

  // Web服务器启动
  server.on("/", handleRoot);
  server.on("/data.csv", sendCSV);
  server.on("/led/on", handleLedOn);
  server.on("/led/off", handleLedOff);
  server.on("/led/status", handleLedStatus);
  server.on("/mode/offline", handleModeOffline);
  server.on("/mode/online", handleModeOnline);
  server.on("/mode/status", handleModeStatus);
  server.on("/status", systemStatus);
  server.begin();

  Serial.println("HTTP服务器启动");
}

/**************** 主循环 ****************/
void loop() {
  ESP.wdtFeed();  // 喂狗

  // 处理网络连接
  checkWiFi();

  // 处理客户端请求
  server.handleClient();

  // 定时记录数据（每2秒）
  static unsigned long lastRecord = 0;
  if (millis() - lastRecord >= 2000) {
    appendCSV();
    lastRecord = millis();
  }

  // 小延迟避免忙等待
  delay(10);
}