# GPU residency and transfer checks · 27 December 2026

Baseline 13589d9. Meridia, Bothnia 14, published weather, 10 km geometry,
three-pixel refinement, 1280 × 720. The [package controls](../PACKAGES.md#streaming-worlds)
and [authority boundary](../MASTER_DESIGN.md) apply to all regional worlds.
No save, network, collision or material schema change.

## Implementation and trade-offs

1. Record host-visible writes by memory type, explicit buffer and image upload copies, uniform writes, cache returns, changed ranges and fence readiness. Vulkan logs heap flags. The two mapped counters sum to the existing bytes field. Uniform writes are separate. Device copies can cover the same data as host writes. Do not add these figures to estimate PCIe traffic.
2. On discrete devices, stage streamed terrain and plant records through reusable upload blocks into device-local buffers. Publish the copies before compute or vertex access. Other adapters use coherent mapped writes directly. See the [Vulkan memory guide](https://docs.vulkan.org/guide/latest/memory_allocation.html).
3. Retain a bounded queue of recently removed pages. Match both key and immutable source identity. Reuse expired allocations by size. Returning to an evicted or regenerated page still costs an upload.
4. Keep vegetation ranges across frames. Compare ordered records and skip matching prefixes and suffixes. Camera changes can still rebuild near lists, and a shift in ordering can force a large update.
5. Encode regional ground normals in two signed 16-bit components. The explicit record falls from 52 to 44 bytes. Retain full precision for packed road values, edited positions and tint. Hard meshes keep their original format.
6. Keep comparison copies for editable 32 m pages with soil. Upload a continuous changed range. A layout change can invalidate the remaining tail. A larger allocation requires a full write. The CPU copy consumes extra memory, and CPU terrain generation still rebuilds changed pages.
7. Cull and orient distant regional canopy cards with a compute pass and indexed indirect draws. Stable 64-entry batches preserve traversal order. CPU selection retains broad bounds, distance bands, close detail, shadows and ground cover. Profiling mirrors final counts on CPU. Unsupported feature combinations and oversized dispatches use the CPU path. No simulation readback.
8. Reconstruct regular grid and skirt coordinates from the shared index pattern and a page origin. Eligible pages use 24-byte height, tint, material and normal records. Extra geometry, near edits and nonzero pattern fields keep explicit coordinates.
9. Split shader parameters into 3,904 bytes of shared arrays, 544 bytes of view and other fields, and 32 bytes of draw selectors. Each command buffer writes the first copy and reuses unchanged regions across subsequent bindings.
10. Submit prior work before collecting the next CPU vegetation lists. Reuse mapped storage only after the owning fence. Count already-completed fences when profiling. Keep presentation, capture and resize synchronisation.

## Measurements

Linux Mesa 25.0.7 llvmpipe, LLVM 19.1.7, Vulkan, GCC C++20 -O1.
Nine settled poses in tests/forest.cpp cover flight, ground, scope, prone,
vehicle, local traffic, verge, PiP and return. Sum initial uploads once per
pose. The 45 repeat draws per run require zero landscape and plant uploads.
The staged mode exercises the discrete copy commands on shared memory.
Validation layers reported no errors on the final staged route.

| Counter | Baseline | Revised | Reduction |
| --- | ---: | ---: | ---: |
| Landscape bytes written | 67,997,484 | 48,601,680 | 28.5% |
| Plant bytes written | 7,210,836 | 6,031,956 | 16.3% |
| Combined bytes written | 75,208,320 | 54,633,636 | 27.4% |
| Peak reported landscape buffer capacity | 42,520,576 | 35,708,928 | 16.0% |
| Landscape upload entering PiP | 18,625,984 | 7,543,780 | 59.5% |

Peak capacity excludes vegetation, CPU copies, staging, attachments and
driver overhead. The nine staged captures recorded 114 page hits and
7,295,632 bytes skipped from those hits. The full-screen scope increased
plant writes from 461,124 to 576,960 bytes. A deliberate page exit and
return wrote zero terrain bytes on return. A single tint edit wrote 44
bytes and skipped 56,276. Actual deformation can change many more records.

Software timing used two runs per revision in baseline, revised, revised,
baseline order. The 90 completed draws per revision include fence waits
and exclude travel, initial uploads, capture, presentation and simulation.

| Software draw ms | Median | P95 | Worst |
| --- | ---: | ---: | ---: |
| Baseline | 132.14 | 265.11 | 289.11 |
| Revised | 136.44 | 283.95 | 297.94 |

Median software draw time regressed 3.3%. This workload measures repeated
draws after uploads. It cannot validate discrete bandwidth, real-time
frame pacing, driving or a hardware speedup. Check first and repeat passes,
motion, PiP, RAM and dedicated memory on the next scheduled Windows run.
The 0.5 MiB/frame and 0.25 ms upload targets remain unverified.

## Reproducing the review

Build the shaders together using tests/vulkan_shaders.py. Run the Vulkan
forest probe with the staged manifest, a capture prefix and published for
timing, published-diagnostic for counters or staged for copy-path validation.
Use tests/compare_world.py on the capture prefixes. Exact baseline pixel
identity fails. Normal packing changed individual channels by up to three
levels on the ground. Far card projection changed thirteen additional
flight pixels, with a peak difference of 66. The staged and direct paths
matched exactly across the nine poses and three species fixtures. The
reference OpenGL and Vulkan graphics regressions, package distributor and
benchmark validator tests passed.

An external test package requiring core 1 and bothnia 14 inherited
bothnia.world and bothnia.explore under new identifiers. Its direct-memory
diagnostic run matched all twelve stock captures and both upload totals.
