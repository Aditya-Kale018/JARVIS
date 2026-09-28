# J.A.R.V.I.S.

**Judgement and Adaptive Reasoning Virtual Intelligence System**  
A clean, lightweight C++ terminal assistant that tells you what task to work on right now based on your energy, time, and task priority.

---

## 🚀 How to Run

### Option 1: Direct Compile (Recommended)
```bash
g++ -std=c++17 main.cpp -o jarvis
./jarvis
```

### Option 2: Using CMake
```bash
cmake -B build
cmake --build build
./build/jarvis
```

---

## 📁 Project Structure

```
JARVIS/
├── main.cpp           # Entire application in ~300 lines of clean C++
├── CMakeLists.txt     # Minimal build file
├── README.md          # Project guide
└── data/
    └── tasks.csv      # Tasks persistence
```

---

## 🧠 OOP Concepts Used
1. **Encapsulation:** `Task` and `UserState` classes protect internal state with getters and validation.
2. **Abstraction:** Pure virtual base class `Rule` defines the scoring interface.
3. **Inheritance & Polymorphism:** `PriorityRule`, `EnergyRule`, and `TimeRule` inherit from `Rule` and implement custom scoring evaluated dynamically at runtime.
4. **Composition:** `TaskManager` owns and manages a collection of `Task` objects.
