/* One instance of a Coprocessor model (coprocessor.h), made from a shared
 * library. */

#ifndef __CPU_MINOR_COPROCESSOR_MODEL_HH__
#define __CPU_MINOR_COPROCESSOR_MODEL_HH__

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "base/statistics.hh"
#include "cpu/minor/coprocessor.h"

namespace gem5
{

namespace minor
{

/** A model's counters as the group 'cp', one scalar cp.<group>.<name> per
 *  entry. A reset takes the model's cumulative values as the base; a dump
 *  shows each value less its base. */
class CoprocessorStats : public statistics::Group
{
  public:
    /** Fatal if the model's list of statistics breaks coprocessor.h */
    CoprocessorStats(statistics::Group *parent,
        const cp_descriptor *descriptor, void *self);

    void resetStats() override;
    void preDumpStats() override;

  private:
    struct CounterGroup : public statistics::Group
    {
        CounterGroup(statistics::Group *cp, const std::string &name);

        std::vector<std::unique_ptr<statistics::Scalar>> counters;
    };

    /** Each entry's value as of now, cumulative since create */
    std::vector<uint64_t> read() const;

    const cp_descriptor *descriptor;
    void *self;

    std::vector<std::unique_ptr<CounterGroup>> groups;

    /** Per entry, the statistic that shows it */
    std::vector<statistics::Scalar *> scalarOf;

    std::vector<uint64_t> base;
};

class CoprocessorModel
{
  public:
    /** Fatal if the library cannot be used, the model refuses the keys or
     *  has no instruction of a name in slot_insns; the model's statistics,
     *  if it has any, go under parent */
    CoprocessorModel(const std::string &path,
        const std::vector<std::string> &keys,
        const std::vector<std::string> &values,
        const std::vector<std::string> &slot_insns,
        const std::vector<unsigned int> &slots_per_register,
        statistics::Group *parent);

    ~CoprocessorModel();

    CoprocessorModel(const CoprocessorModel &) = delete;
    CoprocessorModel &operator=(const CoprocessorModel &) = delete;

    bool
    owns(uint32_t bits) const
    {
        return cp_decode(descriptor, bits) != nullptr;
    }

    /** The functional unit slots the instruction takes for a register */
    unsigned int
    slotsPerRegister(uint32_t bits) const
    {
        auto found = slots.find(cp_decode(descriptor, bits));
        return found == slots.end() ? 0 : found->second;
    }

    bool
    canAccept(const cp_insn &insn, uint64_t now) const
    {
        return descriptor->can_accept(self, &insn, now);
    }

    /** The instruction enters; cycles until its result is ready */
    uint64_t
    issue(const cp_insn &insn, uint64_t id, uint64_t now)
    {
        return descriptor->issue(self, &insn, id, now);
    }

    /** Every issued instruction from first on is taken back */
    void
    squash(uint64_t first, uint64_t now)
    {
        descriptor->squash(self, first, now);
    }

    void
    commit(const cp_insn &insn, uint64_t id, uint64_t now)
    {
        descriptor->commit(self, &insn, id, now);
    }

    bool ticks() const { return descriptor->tick != nullptr; }

    /** Whether the result of an instruction issued with no latency is ready */
    bool
    ready(uint64_t id, uint64_t now) const
    {
        return descriptor->ready(self, id, now);
    }

    bool answersReady() const { return descriptor->ready != nullptr; }

    /** One cycle, before the cycle's other calls */
    void
    tick(uint64_t now)
    {
        descriptor->tick(self, now);
    }

  private:
    /** The table of the library at path; a library is loaded once */
    static const cp_descriptor *load(const std::string &path);

    const cp_descriptor *descriptor;
    void *self;

    /** The slots for a register of each instruction that takes any */
    std::map<const cp_encoding *, unsigned int> slots;

    std::unique_ptr<CoprocessorStats> stats;
};

} // namespace minor
} // namespace gem5

#endif /* __CPU_MINOR_COPROCESSOR_MODEL_HH__ */
