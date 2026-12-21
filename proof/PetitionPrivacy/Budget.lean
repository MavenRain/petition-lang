import PetitionPrivacy.Sampling
import PetitionPrivacy.Hybrid

namespace PetitionPrivacy.PTZ4

inductive Sampler where
  | masks
  | key
  | equation
  | fri
  | pad

namespace Sampler

def words : Sampler → Nat
  | .masks => 512 * k
  | .key => 4096 / 4
  | .equation => 24576 / 4
  | .fri => 384 / 4
  | .pad => pointWords

def coordinates := width .committed + checks

def need : Sampler → Nat
  | .masks => Mode.committed.columns * freeRows + lanes * (4 * k - 1)
  | .key => coordinates - 1
  | .equation => 2 * Mode.publicResult.columns + 25 + 25 + 2 * 14 + 3 + fixedRows
  | .fri => 12
  | .pad => coordinates

def exponent : Sampler → Fin 1025
  | .masks => 1024
  | .key => 1024
  | .equation => 1024
  | .fri => 244
  | .pad => 424

def cost (j : Sampler) := unitCost j.exponent

theorem fits : ∀ j : Sampler,
    32 * j.words + 4 * j.need + j.exponent.val ≤ 31 * j.words + 4 * (j.words + 1)
  | .masks => of_decide_eq_true rfl
  | .key => of_decide_eq_true rfl
  | .equation => of_decide_eq_true rfl
  | .fri => of_decide_eq_true rfl
  | .pad => of_decide_eq_true rfl

/-- Any fixed schedule of ordinary and nonzero draws within the cap. -/
abbrev Requests (j : Sampler) := {ds : List Sampling.Draw // ds.length ≤ j.need}

def exhaustion (j : Sampler) (ds : j.Requests) :=
  Sampling.exhaust j.words ds.val

theorem bound (j : Sampler) (ds : j.Requests) : AtMost (j.exhaustion ds) j.cost :=
  Sampling.tail (ds := ds.val) (b := j.exponent)
    (Nat.le_trans (Nat.add_le_add_right
      (Nat.add_le_add_left (Nat.mul_le_mul_left 4 ds.property) _) _) (fits j))

def padRequests : pad.Requests :=
  ⟨List.replicate pad.need .field, Nat.le_of_eq List.length_replicate⟩

end Sampler

namespace Budget

def unopened := maxAttempts * (passes * hidden)
def opened := maxAttempts * (passes * queries)
def ids := maxAttempts * 2
def masks := maxAttempts * passes
def keys := maxAttempts * passes
def equations := maxAttempts * (passes * 2 * lanes)
def fri := maxAttempts * (passes * lanes)

def sampling :=
  unopened * Sampler.pad.cost + opened * (sampleCost + Sampler.pad.cost) +
  masks * Sampler.masks.cost + keys * Sampler.key.cost +
  equations * Sampler.equation.cost + fri * Sampler.fri.cost

def total := unopened * sampleCost + sampling + ids * sampleCost

/-- The documented, slightly looser allowance, including spare slots. -/
def published := maxAttempts *
  ((passes * points + 2) * (sampleCost + unitCost 424) +
    32 * unitCost 244 + 256 * unitCost 1024)

theorem counts :
    unopened + opened = maxAttempts * passes * points ∧
    fri = 32 * maxAttempts ∧ masks + keys + equations = 68 * maxAttempts :=
  of_decide_eq_true rfl

-- Reduce the integer numerators in units of 2^-1024 in the kernel.
set_option exponentiation.threshold 1024

theorem fits :
    total ≤ published ∧ published < unitCost 197 ∧
    total + total < unitCost 196 :=
  of_decide_eq_true rfl

theorem sufficient :
    unitCost 194 + total < unitCost 192 ∧
    (unitCost 194 + total) + (unitCost 194 + total) < unitCost 192 :=
  of_decide_eq_true rfl

/-- The native Petition check works in units of 2^-256. Round each
smaller charge up to one unit before doing the lifetime arithmetic. -/
def rounded (bits : Fin 1025) := 2 ^ (256 - bits.val)

def nativeAttempt :=
  let pointCharge := points * (rounded 246 + rounded Sampler.pad.exponent)
  let tapes := rounded Sampler.masks.exponent + rounded Sampler.key.exponent +
    lanes * (2 * rounded Sampler.equation.exponent + rounded Sampler.fri.exponent)
  passes * (pointCharge + tapes)

def nativeCharge (attempts inputs results : Nat) :=
  attempts * nativeAttempt + (inputs + results) * rounded 246

def nativeTotal := nativeCharge maxAttempts maxAttempts maxAttempts

theorem nativeCap (a i o : Nat) :
    nativeCharge (maxAttempts - a) (maxAttempts - i) (maxAttempts - o) ≤ nativeTotal :=
  Nat.add_le_add (Nat.mul_le_mul_right _ (Nat.sub_le ..))
    (Nat.mul_le_mul_right _ (Nat.add_le_add (Nat.sub_le ..) (Nat.sub_le ..)))

def nativeComparison := 2 * (nativeTotal + 2 ^ 62)

theorem nativeBound :
    total ≤ nativeTotal * 2 ^ 768 ∧
    32 * nativeTotal < 2 ^ 64 ∧ 16 * (2 * nativeTotal) < 2 ^ 64 ∧
    2 * (unitCost 194 + total) ≤ nativeComparison * 2 ^ 768 ∧
    nativeComparison < 2 ^ 64 :=
  of_decide_eq_true rfl

end Budget
end PetitionPrivacy.PTZ4
