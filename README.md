# CLEO Loader (GTA SA iOS, no jailbreak)

ตัวนี้เป็น "file loader": เกมเปิดไฟล์ไหนแบบอ่านอย่างเดียว ถ้ามีไฟล์ชื่อเดียวกันใน
`Documents/CLEO/` จะใช้ไฟล์นั้นแทน (เช่น วาง `mainV1.scm` ที่คอมไพล์จาก Sanny Builder).
ไม่มีไฟล์ = เกมทำงานปกติ. ไม่ได้โหลด .cs หลายสคริปต์แบบ CLEO จริง.

## ขั้นตอน
1. สร้าง `cleoloader.dylib`: อัปโหลดโฟลเดอร์นี้ขึ้น GitHub แล้วรัน Actions "build"
   (หรือบน Mac: `make`) ดาวน์โหลด artifact `cleoloader`
2. (ไม่บังคับ) ให้เห็นโฟลเดอร์ใน Files app: `python3 enable_files_app.py gtasa.ipa gtasa_files.ipa`
3. Sideloadly: ลาก IPA, Advanced Options > Inject dylibs/frameworks > เพิ่ม `cleoloader.dylib`, ติดตั้ง
4. เปิดเกมหนึ่งครั้ง จะมีโฟลเดอร์ `Documents/CLEO/` และไฟล์ `cleo_loader.log`
5. วาง `mainV1.scm` ลงใน `Documents/CLEO/` แล้วเปิดเกมใหม่

ถ้าไม่ได้ผล เปิด `cleo_loader.log`: ต้องเห็น `fopen_hooked=1`; ถ้ามีบรรทัด `override:` แปลว่าเกมอ่านไฟล์ของคุณแล้ว
