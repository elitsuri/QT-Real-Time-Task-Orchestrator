# Quick Start Guide - Real Time Task Orchestrator

## התקנה מהירה

### Windows

1. **התקן Qt**:
   - הורד מ-https://www.qt.io/download
   - התקן Qt 6.x עם MSVC או MinGW

2. **הגדר סביבה**:
   ```cmd
   SET Qt6_DIR=C:\Qt\6.x\msvc2019_64\lib\cmake\Qt6
   ```

3. **בנה את הפרויקט**:
   ```cmd
   cd RealTimeTaskOrchestrator
   build.bat
   ```

4. **הרץ**:
   ```cmd
   cd build\Release
   TaskOrchestrator.exe
   ```

### Linux

1. **התקן Qt**:
   ```bash
   sudo apt-get install qt6-base-dev cmake build-essential
   ```

2. **בנה את הפרויקט**:
   ```bash
   cd RealTimeTaskOrchestrator
   ./build.sh
   ```

3. **הרץ**:
   ```bash
   cd build
   ./TaskOrchestrator
   ```

---

## פתיחה ב-Visual Studio

### אופן 1: פתיחת Solution

1. הרץ את `build.bat`
2. פתח את הקובץ:
   ```
   RealTimeTaskOrchestrator\build\RealTimeTaskOrchestrator.sln
   ```

### אופן 2: פתיחה ישירה של CMake

1. פתח Visual Studio
2. **File → Open → CMake...**
3. בחר את הקובץ:
   ```
   RealTimeTaskOrchestrator\CMakeLists.txt
   ```
4. Visual Studio יקונפג אוטומטית

---

## שימוש מהיר

### 1. יצירת Worker

![Control Panel](https://via.placeholder.com/400x100?text=Control+Panel)

- **Threads**: 4 (מומלץ)
- **Strategy**: FIFO או Priority
- לחץ **Spawn Worker**

### 2. שליחת משימות

- בחר Worker מהרשימה
- **Type**: Computation
- **Priority**: 5
- לחץ **Send Task**

### 3. צפייה בגרפים

הגרפים יתעדכנו אוטומטית:
- **CPU Load** (אדום)
- **Active Threads** (כחול)
- **Response Time** (ירוק)

---

## פקודות מקלדת

| מקש | פעולה |
|-----|-------|
| Ctrl+Z | Undo |
| Ctrl+Y | Redo |

---

## קבצים חשובים

```
RealTimeTaskOrchestrator/
├── CMakeLists.txt           # קובץ CMake ראשי
├── build.bat                # סקריפט בנייה Windows
├── build.sh                 # סקריפט בנייה Linux
│
├── docs/
│   ├── README_HE.md         # תיעוד מקיף בעברית
│   └── ARCHITECTURE_HE.md   # ארכיטקטורה מפורטת
│
├── include/                 # קבצי Header
│   ├── core/
│   └── gui/
│
├── src/                     # קבצי מקור
│   ├── Main.cpp            # Entry point
│   ├── core/
│   ├── gui/
│   └── worker/
│
└── tests/                   # בדיקות יחידה
```

---

## פתרון בעיות

### Qt לא נמצא
```bash
# Linux
export Qt6_DIR=/path/to/Qt/6.x/gcc_64/lib/cmake/Qt6

# Windows
SET Qt6_DIR=C:\Qt\6.x\msvc2019_64\lib\cmake\Qt6
```

### שגיאת קומפילציה
- וודא C++20 support
- וודא Qt 6.x או Qt 5.15+
- נקה את build directory:
  ```bash
  rm -rf build
  mkdir build
  ```

### WorkerProcess לא נמצא
- וודא שה-build הצליח
- בדוק ש-WorkerProcess קיים בתיקיית build

---

## לעזרה נוספת

ראה:
- **docs/README_HE.md** - תיעוד מלא
- **docs/ARCHITECTURE_HE.md** - ארכיטקטורה מפורטת

---

## תכונות עיקריות

✅ תהליכים מרובים (Multi-Processing)
✅ תהליכונים מרובים (Multi-Threading)
✅ IPC עם QLocalSocket
✅ ממשק גרפי דינמי
✅ גרפים בזמן אמת
✅ 5 תבניות עיצוב
✅ STL מתקדם
✅ בדיקות יחידה
✅ Undo/Redo
✅ 4 אסטרטגיות תזמון

---
