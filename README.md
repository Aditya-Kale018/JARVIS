# J.A.R.V.I.S.
### **Judgement and Adaptive Reasoning Virtual Intelligence System**
*Personal Decision & Burnout Prevention Intelligence Engine*

---

## 🎯 The Real Problem JARVIS Solves

Students and engineers don't struggle because they lack to-do list apps; they struggle because of **decision paralysis, cognitive overload, and burnout**:
1. **Decision Fatigue:** When staring at 10+ pending tasks with competing deadlines, which one should you start right now?
2. **Burnout & Energy Mismatches:** Trying to tackle an intense, high-energy academic task when exhausted or stressed leads to frustration and low quality work.
3. **Capacity Blindness:** Committing to 6 hours of work in a 2-hour free block.
4. **Dependency Bottlenecks:** Starting a task before its prerequisites are completed or getting stuck in dependency loops.

**JARVIS solves this deterministically** without black-box AI. It computes a transparent, multi-factor decision score considering **deadlines, cognitive energy, available time, device battery, and prerequisite dependencies**.

---

## 🏗️ Architecture & File Breakdown (12 Files Total)

The project strikes the ideal balance between professional modularity and clean, readable code (no over-engineering across 80+ files):

```
JARVIS/
├── CMakeLists.txt        # Clean build script
├── README.md             # Project documentation
├── data/                 # Persistent storage
│   ├── tasks.csv         # Task records with dependencies & categories
│   └── history.csv       # Decision audit log
└── src/
    ├── Task.hpp          # Task entity definition & enums
    ├── Task.cpp          # Task validation & string conversion
    ├── UserState.hpp     # User cognitive & hardware state
    ├── Rule.hpp          # Abstract Rule base & concrete rule declarations
    ├── Rule.cpp          # Scoring algorithms & cycle detection logic
    ├── DecisionEngine.hpp# Pipeline, conflict detector & simulator headers
    ├── DecisionEngine.cpp# 7-factor evaluation, workload audit & what-if engine
    ├── Storage.hpp       # File persistence & task manager declarations
    ├── Storage.cpp       # CSV parsing, CRUD operations & history logger
    ├── UI.hpp            # Terminal display & input validation declarations
    ├── UI.cpp            # Visual meters, ASCII tables & interactive CLI
    └── main.cpp          # App orchestrator & main navigation loop
```

---

## 🧠 OOP Concepts Explored

1. **Encapsulation:**
   - `Task` and `UserState` protect private state variables with validated accessors and setters (`std::clamp` range enforcement).
2. **Abstraction:**
   - Pure virtual base class `Rule` with `virtual RuleResult evaluate(...) const = 0` creates a clean contract for all scoring logic.
3. **Inheritance & Runtime Polymorphism:**
   - 7 distinct rule classes (`DeadlineRule`, `PriorityRule`, `EnergyRule`, `TimeRule`, `BatteryRule`, `EmergencyRule`, `DependencyRule`) inherit from `Rule` and are evaluated dynamically via `std::vector<std::unique_ptr<Rule>>`.
4. **Composition:**
   - `JarvisApp` owns `Storage`, `UserState`, and `DecisionEngine`.
   - `Storage` strictly owns the collection of `Task` objects.
5. **Advanced Algorithms:**
   - **Graph Cycle Detection:** Depth-First Search (DFS) on task prerequisite chains to catch circular dependency deadlocks.
   - **Piecewise Deadline Urgency:** Multi-tier urgency calculations.

---

## 🚀 How to Build & Run

### Direct Single Command (Recommended)
```bash
clang++ -std=c++17 src/*.cpp -Isrc -o jarvis
./jarvis
```

### Or Using CMake
```bash
mkdir -p build && cd build
cmake ..
make
./jarvis
```
