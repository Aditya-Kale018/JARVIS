# J.A.R.V.I.S.

**Judgement and Adaptive Reasoning Virtual Intelligence System**  
A terminal-based, offline, deterministic decision-support tool written in modern C++17. JARVIS evaluates your current situation (energy, stress, available time, battery) against your tasks and tells you what to do right now — with transparent, rule-based scoring and risk analysis.

Zero external dependencies, no AI/ML, no network required.

---

## 🚀 Quick Start

### Build with CMake
```bash
mkdir -p build && cd build
cmake ..
make
```

### Or Compile Directly (Zero Setup)
```bash
g++ -std=c++17 src/main.cpp -o jarvis
```

---

## 💻 Run the Application

```bash
./build/jarvis
# or
./jarvis
```

### Run Built-in Unit Tests
```bash
./build/jarvis --test
```

---

## 📁 Project Structure

```
JARVIS/
├── CMakeLists.txt     # Simple build script
├── README.md          # Project guide
├── data/              # CSV & text persistence
│   ├── tasks.csv
│   ├── user_state.txt
│   ├── history.csv
│   └── settings.txt
└── src/
    └── main.cpp       # Complete application (Clean C++, No header overhead)
```
