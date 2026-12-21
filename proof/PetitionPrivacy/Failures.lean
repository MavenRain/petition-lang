import PetitionPrivacy.Budget
import PetitionPrivacy.Events

namespace PetitionPrivacy.PTZ4

def indicator (b : Bool) : Score :=
  if b then fun r => 2 ^ (1024 + r) else fun (_r : Nat) => 0

/-- The test sees one 2688-byte string, interpreted big-endian.
It takes the top 31 bits of each 32-bit word. The largest mode needs
399 ordinary field elements. -/
def shortPad (z : PointString) := decide ((sampled z).length < Sampler.pad.need)

def padTest (z : PointString) := indicator (shortPad z)

/-- All the words for one slot have the ordinary uniform product law.
The sequence of requests may vary across histories. Unused slots can
be filled by independent, unobserved draws and an empty request. -/
structure UniformFailure {Ω : Type} (p : Probability Ω) (j : Sampler) where
  requests : Ω → j.Requests
  tape : Ω → List Sampling.Word
  uniform : ∀ test : List Sampling.Word → Bool,
    p.mass (fun w => test (tape w)) = Sampling.probability j.words test

variable {Ω : Type} {s : Sources} {p : Probability Ω} {j : Sampler}

def UniformFailure.event (f : UniformFailure p j) : Event Ω :=
  fun w => Sampling.refused (f.requests w).val (f.tape w)

def UniformFailure.bounded (f : UniformFailure p j) : ExceptionSet p j.cost :=
  let worst : j.Requests :=
    ⟨List.replicate j.need .nonzero, Nat.le_of_eq List.length_replicate⟩
  let bad : Event Ω := fun w => Sampling.refused worst.val (f.tape w)
  let sub : ∀ w, f.event w → bad w :=
    fun w => Sampling.dominates (f.tape w) (f.requests w).val j.need (f.requests w).property
  let exact := (f.uniform (Sampling.refused worst.val)).trans
    (Sampling.exactProbability j.words worst.val)
  let upper : AtMost (p.mass bad) j.cost :=
    Eq.mpr (congrArg (fun x => AtMost x j.cost) exact) (j.bound worst)
  ⟨f.event, fun r => Nat.le_trans (p.monotone sub r) (upper r)⟩

/-- A uniform string projects to independent uniform 31-bit words.
The test at a revealed seed only asks whether sampling failed. -/
structure OpenTest (s : Sources) : Prop where
  allowed : s.point.eligible padTest
  uniform : ∀ test : List Sampling.Word → Bool,
    s.point.uniform.mean (fun z => indicator (test (projectWords z))) =
      Sampling.probability pointWords test

theorem OpenTest.exact (t : OpenTest s) :
    s.point.uniform.mean padTest = Sampler.pad.exhaustion Sampler.padRequests :=
  let ds := Sampler.padRequests.val
  let same : padTest = fun z => indicator (Sampling.refused ds (projectWords z)) :=
    funext fun z => congrArg indicator
      (Sampling.fieldShort (projectWords z) Sampler.pad.need).symm
  (congrArg s.point.uniform.mean same).trans
    ((t.uniform (Sampling.refused ds)).trans (Sampling.exactProbability pointWords ds))

structure OpenFailure {Ω : Type} (s : Sources) (p : Probability Ω) where
  seed : Ω → Seed
  uniform : ∀ test : Seed → Bool,
    p.mass (fun w => test (seed w)) = s.seeds.mean (fun r => indicator (test r))

def OpenFailure.event (f : OpenFailure s p) : Event Ω :=
  fun w => shortPad (Generator.point (f.seed w))

theorem OpenFailure.testLaw (f : OpenFailure s p) (check : PointString → Bool) :
    p.mass (fun w => check (Generator.point (f.seed w))) =
      s.seeds.mean ((fun z => indicator (check z)) ∘ Generator.point) :=
  f.uniform (check ∘ Generator.point)

def OpenFailure.bounded (f : OpenFailure s p) (prg : Hiding s) (test : OpenTest s) :
    ExceptionSet p (sampleCost + Sampler.pad.cost) :=
  let uniform : AtMost (s.point.uniform.mean padTest) Sampler.pad.cost :=
    Eq.mpr (congrArg (fun x => AtMost x Sampler.pad.cost) test.exact)
      (Sampler.bound .pad Sampler.padRequests)
  let bound := (prg.point padTest test.allowed).bound uniform
  ⟨f.event, Eq.mpr (congrArg (fun x => AtMost x (sampleCost + Sampler.pad.cost))
    (f.testLaw shortPad)) bound⟩

/-- Every slot in the lifetime, including discarded and partial attempts.
Comparisons are unconditional marginals. Conditioning on acceptance or
on the observer's final transcript would not suffice. -/
structure Failures {Ω : Type} (s : Sources) (p : Probability Ω) where
  unopened : Fin Budget.unopened → UniformFailure p .pad
  opened : Fin Budget.opened → OpenFailure s p
  masks : Fin Budget.masks → UniformFailure p .masks
  keys : Fin Budget.keys → UniformFailure p .key
  equations : Fin Budget.equations → UniformFailure p .equation
  fri : Fin Budget.fri → UniformFailure p .fri

def Failures.all (f : Failures s p) (prg : Hiding s) (test : OpenTest s) :
    ExceptionSet p Budget.sampling :=
  let pads := ExceptionSet.slots Budget.unopened (fun i => (f.unopened i).bounded)
  let openPads := ExceptionSet.slots Budget.opened (fun i => (f.opened i).bounded prg test)
  let masks := ExceptionSet.slots Budget.masks (fun i => (f.masks i).bounded)
  let keys := ExceptionSet.slots Budget.keys (fun i => (f.keys i).bounded)
  let equations := ExceptionSet.slots Budget.equations (fun i => (f.equations i).bounded)
  let fri := ExceptionSet.slots Budget.fri (fun i => (f.fri i).bounded)
  ((((pads.union openPads).union masks).union keys).union equations).union fri

/-- A concrete reason for a discrepancy between the bounded and
extended experiments. -/
inductive Exhausted (f : Failures s p) (w : Ω) : Prop where
  | unopened (i) (h : (f.unopened i).event w)
  | opened (i) (h : (f.opened i).event w)
  | masks (i) (h : (f.masks i).event w)
  | key (i) (h : (f.keys i).event w)
  | equation (i) (h : (f.equations i).event w)
  | fri (i) (h : (f.fri i).event w)

theorem Failures.covers (f : Failures s p) (prg : Hiding s) (test : OpenTest s)
    (w : Ω) : Exhausted f w → (f.all prg test).event w
  | .unopened i h => .inl (.inl (.inl (.inl (.inl
      (ExceptionSet.slotsCover Budget.unopened (fun j => (f.unopened j).bounded) i w h)))))
  | .opened i h => .inl (.inl (.inl (.inl (.inr
      (ExceptionSet.slotsCover Budget.opened (fun j => (f.opened j).bounded prg test) i w h)))))
  | .masks i h => .inl (.inl (.inl (.inr
      (ExceptionSet.slotsCover Budget.masks (fun j => (f.masks j).bounded) i w h))))
  | .key i h => .inl (.inl (.inr
      (ExceptionSet.slotsCover Budget.keys (fun j => (f.keys j).bounded) i w h)))
  | .equation i h => .inl (.inr
      (ExceptionSet.slotsCover Budget.equations (fun j => (f.equations j).bounded) i w h))
  | .fri i h => .inr
      (ExceptionSet.slotsCover Budget.fri (fun j => (f.fri j).bounded) i w h)

theorem Failures.bound (f : Failures s p) (prg : Hiding s) (test : OpenTest s)
    {finite extended : Event Ω}
    (agree : ∀ w, (finite w ↔ extended w) ∨ Exhausted f w) :
    Close (p.mass finite) (p.mass extended) Budget.sampling :=
  (f.all prg test).difference (fun w => (agree w).imp id (f.covers prg test w))

end PetitionPrivacy.PTZ4
