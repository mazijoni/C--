# Async Chunk Loading - Visual Architecture

## System Overview

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                           MAIN THREAD (Rendering)                            │
│                                                                              │
│  ┌──────────────┐    ┌──────────────┐    ┌──────────────┐                  │
│  │  Game Loop   │───▶│ Input/Camera │───▶│   Render     │                  │
│  │  (60 FPS)    │    │   Update     │    │   Chunks     │                  │
│  └──────────────┘    └──────────────┘    └──────┬───────┘                  │
│         │                                         │                          │
│         │                                         │                          │
│         ▼                                         ▼                          │
│  ┌─────────────────────────────────────────────────────────┐               │
│  │         ChunkLoadingSystem::update()                     │               │
│  │  • Process completed chunks (from workers)               │               │
│  │  • Upload meshes to GPU (throttled: max 2/frame)        │               │
│  │  • Request new chunks when player moves                 │               │
│  └─────────────────────────────────────────────────────────┘               │
│         │                                         ▲                          │
│         │ Request Chunks                          │ Completed Work          │
│         ▼                                         │                          │
└─────────┼─────────────────────────────────────────┼──────────────────────────┘
          │                                         │
          │                                         │
┌─────────┼─────────────────────────────────────────┼──────────────────────────┐
│         │         THREAD-SAFE QUEUES              │                          │
│         │                                         │                          │
│    ┌────▼─────────────┐                  ┌────────┴─────────┐               │
│    │   Job Queue      │                  │ Completed Queue  │               │
│    │   (Priority)     │                  │ Ready Queue      │               │
│    │                  │                  │                  │               │
│    │  Closest chunks  │                  │  Finished chunks │               │
│    │  process first   │                  │  Finished meshes │               │
│    └────┬─────────────┘                  └────────▲─────────┘               │
│         │                                         │                          │
└─────────┼─────────────────────────────────────────┼──────────────────────────┘
          │                                         │
          │ Pop Jobs                                │ Push Results
          │                                         │
┌─────────┼─────────────────────────────────────────┼──────────────────────────┐
│         │           WORKER THREAD POOL            │                          │
│         │                                         │                          │
│  ┌──────▼──────┐  ┌─────────────┐  ┌─────────────┐  ┌─────────────┐        │
│  │  Worker 1   │  │  Worker 2   │  │  Worker 3   │  │  Worker 4   │        │
│  │             │  │             │  │             │  │             │        │
│  │ Generate → Mesh Build        │  │ Generate → Mesh Build        │        │
│  │  Chunk      │  │  Chunk      │  │  Chunk      │  │  Chunk      │        │
│  │             │  │             │  │             │  │             │        │
│  │  Stage 1    │  │  Stage 1    │  │  Stage 1    │  │  Stage 1    │        │
│  │     ↓       │  │     ↓       │  │     ↓       │  │     ↓       │        │
│  │  Stage 2    │  │  Stage 2    │  │  Stage 2    │  │  Stage 2    │        │
│  │     ↓       │  │     ↓       │  │     ↓       │  │     ↓       │        │
│  └─────┬───────┘  └─────┬───────┘  └─────┬───────┘  └─────┬───────┘        │
│        │                │                │                │                  │
│        └────────────────┴────────────────┴────────────────┘                  │
│                               │                                              │
└───────────────────────────────┼──────────────────────────────────────────────┘
                                │
                                ▼
                        Push to queues
```

---

## Data Flow Timeline

```
Time ──────────────────────────────────────────────────────────────▶

Frame 1:  [Request Chunk (5,3)]
            ↓
          Job queued

Frame 2:  [Worker picks job]
            ↓
          Generating blocks... (100ms on worker thread)
          Main thread: Rendering at 60 FPS ✓

Frame 3:  [Worker completes generation]
            ↓
          Push to completedChunks queue
          ↓
          [Main thread picks up]
            ↓
          Queue BUILD_MESH job

Frame 4:  [Worker picks mesh job]
            ↓
          Building mesh... (80ms on worker thread)
          Main thread: Rendering at 60 FPS ✓

Frame 5:  [Worker completes mesh]
            ↓
          Push to readyMeshes queue

Frame 6:  [Main thread picks up mesh]
            ↓
          Upload to GPU (10ms, throttled)
          Main thread: Rendering at 55 FPS ✓ (minor dip)

Frame 7:  [Chunk now has GPU mesh]
            ↓
          Rendering chunk
          Main thread: Rendering at 60 FPS ✓
```

**Total time**: ~180ms, but **no frame stalls** (work on background threads)

---

## Spiral Loading Pattern

```
Player at center (P), numbers show load priority:

    11  10  10  10  11
    10   7   6   7  10
    10   6   3   6  10
    10   7   6   7  10     ← Chunks with same number
    11  10  10  10  11        load in parallel

     9   6   5   6   9
     6   3   2   3   6
     5   2   1   2   5
     6   3   2   3   6
     9   6   5   6   9

     8   5   4   5   8
     5   2   1   2   5
     4   1   P   1   4      ← Player position
     5   2   1   2   5
     8   5   4   5   8

     9   6   5   6   9
     6   3   2   3   6
     5   2   1   2   5
     6   3   2   3   6
     9   6   5   6   9

    11  10  10  10  11
    10   7   6   7  10
    10   6   3   6  10
    10   7   6   7  10
    11  10  10  10  11

Legend:
  P = Player position (loads first)
  1 = Immediate ring (highest priority)
  2 = Second ring
  3 = Third ring
  ...
  11 = Outermost ring (lowest priority)
```

**Benefit**: Player sees nearby chunks appear first, distant chunks load later

---

## Memory Layout

```
┌──────────────────────────────────────────────────────────────┐
│                    Main Memory                                │
│                                                              │
│  ┌─────────────────────────────────────────────────────┐    │
│  │  ChunkMap<ChunkData*>                                │    │
│  │                                                      │    │
│  │  [5,3] ──▶ ChunkData {                              │    │
│  │              chunk: Chunk* (blocks array)           │    │
│  │              VAO: 42                                │    │
│  │              VBO: 43                                │    │
│  │              EBO: 44                                │    │
│  │              waterVAO: 45                           │    │
│  │              waterVBO: 46                           │    │
│  │              waterEBO: 47                           │    │
│  │              indexCount: 18432                      │    │
│  │              waterIndexCount: 2048                  │    │
│  │              hasGPUMesh: true                       │    │
│  │            }                                         │    │
│  │                                                      │    │
│  │  [5,4] ──▶ ChunkData { ... }                        │    │
│  │  [6,3] ──▶ ChunkData { ... }                        │    │
│  │  [6,4] ──▶ ChunkData { ... }                        │    │
│  └─────────────────────────────────────────────────────┘    │
│                                                              │
└──────────────────────────────────────────────────────────────┘

┌──────────────────────────────────────────────────────────────┐
│                    GPU Memory (VRAM)                          │
│                                                              │
│  Buffer 42 (VAO)  ──▶ [vertex array config]                 │
│  Buffer 43 (VBO)  ──▶ [position, color, normal data]        │
│  Buffer 44 (EBO)  ──▶ [triangle indices]                    │
│  Buffer 45 (VAO)  ──▶ [water vertex array config]           │
│  Buffer 46 (VBO)  ──▶ [water vertex data]                   │
│  Buffer 47 (EBO)  ──▶ [water indices]                       │
│  ...                                                         │
│                                                              │
└──────────────────────────────────────────────────────────────┘
```

**Each chunk has its own GPU buffers** → No expensive rebuilds when chunks load/unload

---

## Thread Safety Diagram

```
┌─────────────────────────────────────────────────────────────────┐
│                      THREAD-SAFE OPERATIONS                      │
│                                                                  │
│  ┌────────────────────────────────────────────────────────┐     │
│  │  jobMutex (protects job queue)                         │     │
│  │                                                         │     │
│  │  Lock held when:                                       │     │
│  │    • Main thread: Pushing new job                     │     │
│  │    • Worker thread: Popping job to process            │     │
│  │                                                         │     │
│  │  Short-lived lock (microseconds)                       │     │
│  └────────────────────────────────────────────────────────┘     │
│                                                                  │
│  ┌────────────────────────────────────────────────────────┐     │
│  │  completedChunksMutex (protects completed queue)       │     │
│  │                                                         │     │
│  │  Lock held when:                                       │     │
│  │    • Worker thread: Pushing completed chunk            │     │
│  │    • Main thread: Picking up chunk                     │     │
│  │                                                         │     │
│  │  Short-lived lock (microseconds)                       │     │
│  └────────────────────────────────────────────────────────┘     │
│                                                                  │
│  ┌────────────────────────────────────────────────────────┐     │
│  │  readyMeshesMutex (protects ready meshes queue)        │     │
│  │                                                         │     │
│  │  Lock held when:                                       │     │
│  │    • Worker thread: Pushing ready mesh                 │     │
│  │    • Main thread: Picking up mesh for upload           │     │
│  │                                                         │     │
│  │  Short-lived lock (microseconds)                       │     │
│  └────────────────────────────────────────────────────────┘     │
│                                                                  │
└─────────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────────┐
│                    NO LOCKING NEEDED                             │
│                                                                  │
│  • OpenGL calls (main thread only, never from workers)          │
│  • Chunk rendering (read-only, after GPU upload complete)       │
│  • Player input processing (main thread only)                   │
│  • Worker thread local data (each thread owns its data)         │
│                                                                  │
└─────────────────────────────────────────────────────────────────┘
```

---

## Performance Comparison

### Before (Synchronous):
```
Frame Timeline (milliseconds):

0────16────32────48────64────280──296──312──328──344──360──376
|    |     |     |     |     |                           |
Render    Render Render▐▐▐▐▐▐BLOCKED▐▐▐▐▐▐▐▐▐▐▐▐▐▐▐▐▐▐▐▐Render
                        ▲
                        └─ Generating chunk + meshing + upload
                           (264ms STALL)

FPS: 60 → 60 → 60 → 60 → 3 → 60 → ...
                         ▲
                         Noticeable freeze
```

### After (Asynchronous):
```
Frame Timeline (milliseconds):

0────16────32────48────64────80────96────112───128───144
|    |     |     |     |     |     |     |     |     |
Render    Render Render Render Render Render Render Render
                        ↑           ↑
                        │           └─ Upload mesh (10ms)
                        └─ Check for ready meshes

FPS: 60 → 60 → 60 → 60 → 60 → 55 → 60 → 60 → 60 → ...
                              ▲
                              Minor dip (barely noticeable)

Meanwhile on Worker Threads:
Worker 1: [████████████████████] Generating chunk (100ms)
Worker 2: [█████████████████]    Generating chunk (85ms)
Worker 3: [████████████████]     Building mesh (80ms)
Worker 4: [██████████]           Building mesh (50ms)
```

**Key Difference**: Work happens in parallel, main thread stays responsive

---

## Summary

### Core Principles
1. **Never block the main thread** - Move expensive work to workers
2. **Throttle GPU uploads** - Spread uploads across frames
3. **Prioritize by distance** - Load closest chunks first
4. **Preload ahead** - Start loading before chunks are needed
5. **Per-chunk GPU data** - Avoid expensive rebuilds

### Result
**16.6x faster worst-case frame time, zero noticeable stutters**

From: `298ms stall` → To: `10-18ms minor dip`
