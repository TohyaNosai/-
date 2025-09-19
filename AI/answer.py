import os, tempfile, json, pygame
import speech_recognition as sr
from aip import AipSpeech
from openai import OpenAI
import time, threading
import pvporcupine, pyaudio, struct
ACCESS_KEY   = "b/UQ0AimNOJpydKsZ2Xx3xXkjoPa44MNqxGfIw2mrXITg1/4G3vkhw=="  
KEYWORD_PATHS = ["智慧花园_zh_windows_v3_0_0.ppn"]   
APP_ID = '119904868'
API_KEY = '0VMuBA8pqpg8YZl2CxvoArpQ'
SECRET_KEY = 'G426pspfXKwQEvCWz0tvWjaLXSUMWK0n'
baidu = AipSpeech(APP_ID, API_KEY, SECRET_KEY)

openai = OpenAI(
    api_key="sk-ea6906a66bea4a7988d4e9cb2d9ab23a",
    base_url="https://dashscope.aliyuncs.com/compatible-mode/v1"
)

PLANT_JSON = os.path.join(os.path.dirname(__file__), "plants.json")

def get_plant_info(keyword: str) -> str:
    if not os.path.exists(PLANT_JSON):
        return "植物词典文件缺失"
    try:
        with open(PLANT_JSON, encoding="utf-8") as f:
            db = json.load(f)
        return db.get(keyword, {}).get("summary", f"暂无{keyword}的资料")
    except Exception as e:
        return f"词典读取失败：{e}"

def start_wake_listen():
    porcupine = pvporcupine.create(access_key=ACCESS_KEY,keyword_paths=KEYWORD_PATHS,model_path="porcupine_params_zh.pv")
    pa = pyaudio.PyAudio()
    stream = pa.open(rate=16000, channels=1, format=pyaudio.paInt16,
                     input=True, frames_per_buffer=512)
    print("请说“智慧花园”来唤醒我...")
    try:
        while True:
            pcm = stream.read(512, exception_on_overflow=False)
            pcm = struct.unpack_from("h" * 512, pcm)
            if porcupine.process(pcm) >= 0:
                print("[唤醒] 听到“智慧花园”")
                # 立刻回应
                reply = "我在，请说"
                mp3 = tts(reply)
                play(mp3)
                break
    finally:
        stream.close(); pa.terminate(); porcupine.delete()

def record():
    r = sr.Recognizer()
    with sr.Microphone(sample_rate=16000) as src:
        print(">>> 请说话...")
        audio = r.listen(src, timeout=5, phrase_time_limit=5)
    with tempfile.NamedTemporaryFile(delete=False, suffix=".wav") as tmp:
        tmp.write(audio.get_wav_data())
        return tmp.name

def asr(file):
    with open(file, "rb") as f:
        res = baidu.asr(f.read(), 'wav', 16000, {'dev_pid': 1537})
    return res.get('result', [''])[0] if 'result' in res else None



def tts(text):
    audio = baidu.synthesis(text, 'zh', 1, {'spd': 4, 'vol': 5, 'per': 4})
    if isinstance(audio, dict):
        raise RuntimeError("TTS failed")
    with tempfile.NamedTemporaryFile(delete=False, suffix=".mp3") as tmp:
        tmp.write(audio)
        return tmp.name

def play(file):
    pygame.mixer.init()
    pygame.mixer.music.load(file)
    pygame.mixer.music.play()
    while pygame.mixer.music.get_busy():
        pygame.time.Clock().tick(10)
    pygame.mixer.music.unload()
    os.remove(file)



# ---------- 心知天气 ----------
SENIVERSE_KEY = "SGl5FepRlmdZIRZNO"

import re, requests

def get_weather(text="北京"):
    # 1. 只留汉字，取前 4 字
    city = re.sub(r'[^\u4e00-\u9fa5]', '', text)[:4] or "北京"
    url = "https://api.seniverse.com/v3/weather/now.json"
    params = {"key": "SGl5FepRlmdZIRZNO", "location": city,
              "language": "zh-Hans", "unit": "c"}
    try:
        r = requests.get(url, params=params, timeout=5)
        print("[天气] 状态码:", r.status_code, "城市:", city)
        r.raise_for_status()
        now = r.json()["results"][0]["now"]
        return f"{city}现在{now['temperature']}°C，{now['text']}"
    except Exception as e:
        print("[天气] 异常:", e)
        return "天气接口暂时不可用"

def llm(text: str) -> str:
    if "天气" in text:
        # 简单提取城市（“北京天气怎么样”→“北京”）
        city = text.replace("天气", "").replace("怎么样", "").strip()
        if not city:            # 没提到城市就默认北京
            city = "北京"
        return get_weather(city)
    if "介绍" in text :
        # 只留汉字，取最后 4 字当植物名
        kw = re.sub(r'[^\u4e00-\u9fa5]', '', text.replace("介绍", ""))[-4:] or "未知"        
        raw = get_plant_info(kw)
        # 让大模型口语化润色，保持平实风格
        prompt = f"请用平实简洁的语言复述下面内容，不超过100字：\n{raw}"
        rsp = openai.chat.completions.create(
            model="qwen-plus",
            messages=[{"role": "user", "content": prompt}]
        )
        return rsp.choices[0].message.content
    rsp = openai.chat.completions.create(
        model="qwen-plus",
        messages=[{"role": "user", "content": text}]
    )
    return rsp.choices[0].message.content

import time


def main():
    while True:                       # 最外层：永远保持程序存活
        start_wake_listen()           # ① 监听“智慧花园”唤醒
        print(">>> 已唤醒，进入对话循环，说“再见”可退回唤醒层")
        while True:                   # ② 内层：持续对话
            wav = record()
            text = asr(wav)
            os.remove(wav)

            if not text:                # ASR 返回空
                print("未识别到有效语音，继续监听...")
                continue

            print("你:", text)
            # 再见/拜拜 → 退回唤醒层
            if any(k in text for k in ("再见", "拜拜", "结束对话")):
                reply = "好的，随时喊“智慧花园”唤醒我，再见！"
                mp3 = tts(reply)
                play(mp3)
                break                  

            if "关机" in text:
                print("主动关机，程序退出"); return

      

            reply = llm(text)
            print("AI:", reply)
            mp3 = tts(reply)
            play(mp3)

if __name__ == "__main__":
    main()
