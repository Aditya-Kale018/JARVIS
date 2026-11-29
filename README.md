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

## 🏗️ Clean 2-File Architecture

The entire codebase is structured into **exactly two core files** — one header (`.hpp`) and one implementation (`.cpp`), making it clean, easy to read, and effortless to demonstrate in viva/interviews:

```
JARVIS/
├── CMakeLists.txt        # Minimal build script
├── README.md             # Project overview & documentation
├── data/                 # Persistent storage
│   ├── tasks.csv         # Task records with dependencies & categories
│   └── history.csv       # Past decision audit log
└── src/
    ├── jarvis.hpp        # Unified declarations, enums, structs & class interfaces
    └── main.cpp          # Full implementations, algorithms, JarvisApp & main()
```

### Module Organization (inside `jarvis.hpp` & `main.cpp`)
Both files are clearly divided into 7 logical sections:
1. **User State:** Cognitive energy, stress levels, available focus minutes, hardware battery
2. **Task Model:** Encapsulated task attributes, validations, and custom stream operators (`<<`, `==`)
3. **Decision Rules (Polymorphism):** Pure virtual `Rule` base interface and 7 concrete rule subclasses
4. **Decision Engine & What-If Simulator:** Multi-factor scoring, tie-breaking, conflict detection, and counterfactual scenario modeling
5. **Persistence Manager:** CSV file read/write, history logging, and CRUD operations
6. **Human-Centric UI:** Empathy greeting banners, ANSI visual progress meters, and screen transitions
7. **Application Orchestrator:** `JarvisApp` controller with menu navigation and `main()`

---

## 🧠 Core OOP Concepts Demonstrated

1. **Encapsulation:**
   - `Task` and `UserState` hide private data members behind range-validated accessors and mutators (`std::clamp` range enforcement).
2. **Abstraction:**
   - Pure virtual base class `Rule` with `virtual RuleResult evaluate(...) const = 0` creates a strict contract for all decision policies.
3. **Inheritance & Runtime Polymorphism:**
   - 7 distinct rule subclasses (`DeadlineRule`, `PriorityRule`, `EnergyRule`, `TimeRule`, `BatteryRule`, `EmergencyRule`, `DependencyRule`) inherit from `Rule` and are evaluated dynamically via `std::vector<std::unique_ptr<Rule>>`.
4. **Composition:**
   - `JarvisApp` coordinates `Storage`, `UserState`, and `DecisionEngine`.
   - `Storage` manages the collection of `Task` objects.
5. **Operator Overloading:**
   - `operator<<` for formatted console printing and `operator==` for identity comparison.
6. **Advanced Algorithms:**
   - **Graph Cycle Detection:** Depth-First Search (DFS) on prerequisite dependency chains to prevent deadlock loops.
   - **Multi-Factor Scoring & Tie Breaking:** Weighted urgency, priority, stamina, and feasibility scoring.

---

## 🚀 How to Build & Run

### Direct Single Command (Instant)
```bash
clang++ -std=c++17 src/main.cpp -Isrc -o jarvis
./jarvis
```

### Or Using CMake
```bash
mkdir -p build && cd build
cmake ..
cmake --build .
./jarvis
```
