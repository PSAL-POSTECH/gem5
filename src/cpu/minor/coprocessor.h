/* The C boundary between an accelerator model and a simulator. A model exports cp_get_descriptor(). */
#ifndef COPROCESSOR_H
#define COPROCESSOR_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CP_ABI_VERSION 15u

typedef uint64_t cp_cycle_t;
/* Names an issued instruction; later instructions have larger ids. */
typedef uint64_t cp_id_t;
/* What issue returns when the cycle the result is ready is not known yet. */
#define CP_LATENCY_UNKNOWN UINT64_MAX

/* The model decodes an instruction when (bits & mask) == match. `name` is never NULL. */
typedef struct cp_encoding {
  uint32_t match;
  uint32_t mask;
  const char *name;
} cp_encoding;

/* A vector operand is a group of 2^lmul_log2 registers when lmul_log2 > 0, one otherwise. */
typedef struct cp_insn {
  uint32_t bits;
  uint32_t vl;
  uint32_t sew_bits;
  int32_t lmul_log2;
  /* The 32-bit word in front of a 64-bit instruction, else 0. Bits 9:7, 12:10 and 15:13 are bits 7:5 of the
     vector registers bits 11:7, 19:15 and 24:20 of `bits` name; 0 for a field that names none. */
  uint32_t wide;
} cp_insn;

/* get(key): a non-null top-level scalar as written, else NULL. Valid only until create returns. */
typedef struct cp_params {
  void *ctx;
  const char *(*get)(void *ctx, const char *key);
} cp_params;

/* What execute may ask of the simulator. */
typedef struct cp_exec_context {
  void *ctx;
  /* 1: an instruction that traps runs again from its start (Spike), so a trap must leave the model unchanged.
     0: a trap ends the run or never comes back to this instruction (QEMU linux-user). */
  int reexecute;
  uint32_t (*num_lanes)(void *ctx);
  uint32_t (*vlen_bits)(void *ctx);
  /* The vlen_bits/8 bytes of vector register `reg` in `lane`. */
  void *(*vreg)(void *ctx, uint32_t lane, uint32_t reg, int will_write);
  uint64_t (*read_xreg)(void *ctx, uint32_t reg);
  void (*write_xreg)(void *ctx, uint32_t reg, uint64_t value);
  uint64_t (*read_freg)(void *ctx, uint32_t reg);
  /* The value of CSR number `csr` now, whatever the privilege mode. A CSR the hart lacks ends the run. */
  uint64_t (*read_csr)(void *ctx, uint32_t csr);
  void (*read_mem)(void *ctx, uint64_t addr, void *dst, size_t bytes);
  void (*write_mem)(void *ctx, uint64_t addr, const void *src, size_t bytes);
} cp_exec_context;

/* A counter of component `group`, or group "committed" with `name` an encoding's and capacity 0: its commits.
   capacity > 0: the counter is a unit doing at most capacity a cycle; 0: a plain count. Values only grow from create
   on, reset or not. Strings live as long as the instance. */
typedef struct cp_stat {
  const char *group;
  const char *name;
  uint64_t capacity;
} cp_stat;

/* Valid while the library is loaded. Read abi_version first, and nothing else if it differs. */
typedef struct cp_descriptor {
  uint32_t abi_version;
  const char *name;

  /* May be NULL when num_encodings is 0. */
  const cp_encoding *encodings;
  size_t num_encodings;

  /* A new instance, or NULL with the reason in `error`. Instances share no state. */
  void *(*create)(const cp_params *params, char *error, size_t error_size);
  void (*destroy)(void *self);

  /* Functional simulator only. */
  void (*execute)(void *self, const cp_exec_context *context, const cp_insn *insn);

  /* This and the rest down to ready: timing simulator only. Must not change state. */
  int (*can_accept)(void *self, const cp_insn *insn, cp_cycle_t now);
  /* Only after can_accept in this cycle. Returns the cycles until ready, or CP_LATENCY_UNKNOWN. */
  cp_cycle_t (*issue)(void *self, const cp_insn *insn, cp_id_t id, cp_cycle_t now);
  /* Takes back every issued instruction from `first` on: state as if they were never issued. */
  void (*squash)(void *self, cp_id_t first, cp_cycle_t now);
  /* The oldest issued instruction is final. Every issued instruction gets one commit or is squashed. */
  void (*commit)(void *self, const cp_insn *insn, cp_id_t id, cp_cycle_t now);
  /* First in every cycle, in flight or not; then ready, commit and squash, can_accept and issue. May be NULL. */
  void (*tick)(void *self, cp_cycle_t now);
  /* Asked every cycle after issue returned CP_LATENCY_UNKNOWN, until true. May be NULL if it never does. */
  int (*ready)(void *self, cp_id_t id, cp_cycle_t now);

  /* Back to the state create left, statistics aside. May be NULL. */
  void (*reset)(void *self);

  /* The statistics of an instance, asked after create. NULL num_stats means none; else stat and read_stats are set. */
  size_t (*num_stats)(void *self);
  /* Entry i < num_stats, the same for the instance's life; NULL past the end. */
  const cp_stat *(*stat)(void *self, size_t i);
  /* values[i] for each entry i, as of now. Must not change state. */
  void (*read_stats)(void *self, uint64_t *values);
} cp_descriptor;

const cp_descriptor *cp_get_descriptor(void);

/* The encoding that decodes `insn`, NULL if none. */
static inline const cp_encoding *cp_decode(const cp_descriptor *descriptor, uint32_t insn) {
  for (size_t i = 0; i < descriptor->num_encodings; i++) {
    const cp_encoding *e = &descriptor->encodings[i];
    if ((insn & e->mask) == e->match) return e;
  }
  return NULL;
}

#ifdef __cplusplus
}
#endif

#endif
