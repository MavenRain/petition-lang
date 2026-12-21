import PetitionPrivacy.Simulator
import PetitionPrivacy.Score

namespace PetitionPrivacy.PTZ4

def sampleCost := unitCost 246

/-- A single, classical output sample. No seed is given to the test.
Eligibility must cover the observer plus the entire continuation. -/
structure Source (Ω : Type) where
  uniform : Fresh Ω
  eligible : (Ω → Score) → Prop

structure Sources where
  seeds : Fresh Seed
  point : Source PointString
  identifier : Role → Source Identifier
  passes : ∀ m, Fresh (SessionTape m)

def Source.Hiding {Ω : Type} (s : Source Ω) (u : Fresh Seed) (sample : Seed → Ω) : Prop :=
  ∀ test, s.eligible test →
    Close (u.mean (test ∘ sample)) (s.uniform.mean test) sampleCost

structure Hiding (s : Sources) : Prop where
  point : s.point.Hiding s.seeds Generator.point
  identifier : ∀ d, (s.identifier d).Hiding s.seeds (Generator.identifier d)

/-- The two evaluations of one adaptive experiment. Common randomness
and branches may include all other protocol operations. A challenge
node exposes only the output of a fresh, unopened seed. Its two
continuations have the same input type and agree at every leaf.
The second continuation is the single-sample test at this node. -/
inductive PointExperiment (s : Sources) : Nat → Score → Score → Prop where
  | stop {n : Nat} (v : Score) : PointExperiment s n v v
  | common {n : Nat} {Ω : Type} (u : Average Ω) (f g : Ω → Score)
      (next : ∀ x, PointExperiment s n (f x) (g x)) :
      PointExperiment s n (u.mean f) (u.mean g)
  | replace {n : Nat} (f g : PointString → Score) (ok : s.point.eligible g)
      (next : ∀ x, PointExperiment s n (f x) (g x)) :
      PointExperiment s (n + 1) (s.seeds.mean (f ∘ Generator.point))
        (s.point.uniform.mean g)

theorem chargeSample {a b c : Score} {n : Nat} (h : Close a b (n * sampleCost))
    (k : Close b c sampleCost) : Close a c ((n + 1) * sampleCost) :=
  (Nat.succ_mul n sampleCost).symm ▸ h.trans k

theorem PointExperiment.bound {s : Sources} (prg : Hiding s)
    {n : Nat} {a b : Score} (experiment : PointExperiment s n a b) :
    Close a b (n * sampleCost) :=
  PointExperiment.rec (motive := fun count x y _ => Close x y (count * sampleCost))
    (fun v => Close.refl v _)
    (fun u _ _ _ ih => u.convex ih)
    (fun f g ok _ ih =>
      chargeSample (s.seeds.convex (f := f ∘ Generator.point) (g := g ∘ Generator.point)
        (fun r => ih (Generator.point r))) (prg.point g ok))
    experiment

end PetitionPrivacy.PTZ4
