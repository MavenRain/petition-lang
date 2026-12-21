import PetitionPrivacy.Hybrid

namespace PetitionPrivacy.PTZ4

/-- The public interaction tree. A slot name `I` identifies an issuance
at a history. It carries no mask or opening. Common draws can supply
the verifier coins before a session. The continuation may inspect the
whole resulting view, including both passes. -/
inductive Plan (I : Type) : Type 1 where
  | finish (score : Score)
  | draw {Ω : Type} (u : Average Ω) (next : Ω → Plan I)
  | issue (i : I) (role : Role) (next : Identifier → Plan I)
  | session {m : Mode} (p : Challenges m) (next : SessionView m → Plan I)

variable {I : Type}

abbrev Masks (I : Type) := I → Role → Identifier
abbrev Issuer (I : Type) := I → Role → (Identifier → Score) → Score

def generated (s : Sources) (mask : Masks I) : Issuer I :=
  fun i d f => s.seeds.mean (fun r => f (mask i d ^^^ Generator.identifier d r))

def Plan.run (s : Sources) (issuer : Issuer I) : Plan I → Score
  | .finish v => v
  | .draw u k => u.mean fun x => (k x).run s issuer
  | .issue i d k => issuer i d fun y => (k y).run s issuer
  | .session (m := m) p k =>
    (s.passes m).mean fun t => (k (simulateSession p t)).run s issuer

def simulate (s : Sources) (tree : Plan I) : Score :=
  tree.run s (fun _slot d => (s.identifier d).uniform.mean)

/-- Evaluation after the point hybrid and sampler coupling, without
an issuance cap or generator eligibility obligations. -/
inductive HonestRun (s : Sources) (mask : Masks I) : Plan I → Score → Prop where
  | finish (v : Score) : HonestRun s mask (.finish v) v
  | draw {Ω : Type} (u : Average Ω) (k : Ω → Plan I) (f : Ω → Score)
      (next : ∀ x, HonestRun s mask (k x) (f x)) :
      HonestRun s mask (.draw u k) (u.mean f)
  | issue (i : I) (d : Role) (k : Identifier → Plan I) (f : Seed → Score)
      (next : ∀ r, HonestRun s mask (k (mask i d ^^^ Generator.identifier d r)) (f r)) :
      HonestRun s mask (.issue i d k) (s.seeds.mean f)
  | session {m : Mode} (p : Challenges m) (w : ∀ i, Witness (p i))
      (k : SessionView m → Plan I) (f : SessionTape m → Score)
      (next : ∀ t, HonestRun s mask (k (idealSession w t)) (f t)) :
      HonestRun s mask (.session p k) ((s.passes m).mean f)

namespace HonestRun

variable {s : Sources} {mask : Masks I} {tree : Plan I} {x : Score}

/-- With the original IDs, the two-pass simulation is exact. -/
theorem fixedIDs (h : HonestRun s mask tree x) :
    x = tree.run s (generated s mask) :=
  HonestRun.rec (motive := fun plan v (_proof) => v = plan.run s (generated s mask))
    (fun (_score : Score) => rfl)
    (fun u _k _f _next ih => congrArg u.mean (funext ih))
    (fun _i _d _k _f _next ih => congrArg s.seeds.mean (funext ih))
    (fun {m} _p w k _f _next ih =>
      (congrArg (s.passes m).mean (funext ih)).trans
        ((sessionCoupling w).equalMeans (s.passes m).uniform
          (fun v => (k v).run s (generated s mask))))
    h

end HonestRun

/-- Evaluation after the point hybrid and sampler coupling. The trace is
supplied only at a session reached with genuine IDs. Reaching a leaf early
uses no more slots. For an issuance the reduction must be allowed to run
the public simulator on *any* challenge string, including off-path IDs. -/
inductive Honest (s : Sources) (mask : Masks I) : Nat → Plan I → Score → Prop where
  | finish {n : Nat} (v : Score) : Honest s mask n (.finish v) v
  | draw {n : Nat} {Ω : Type} (u : Average Ω) (k : Ω → Plan I) (f : Ω → Score)
      (next : ∀ x, Honest s mask n (k x) (f x)) :
      Honest s mask n (.draw u k) (u.mean f)
  | issue {n : Nat} (i : I) (d : Role) (k : Identifier → Plan I) (f : Seed → Score)
      (ok : (s.identifier d).eligible (fun z => simulate s (k (mask i d ^^^ z))))
      (next : ∀ r, Honest s mask n (k (mask i d ^^^ Generator.identifier d r)) (f r)) :
      Honest s mask (n + 1) (.issue i d k) (s.seeds.mean f)
  | session {n : Nat} {m : Mode} (p : Challenges m) (w : ∀ i, Witness (p i))
      (k : SessionView m → Plan I) (f : SessionTape m → Score)
      (next : ∀ t, Honest s mask n (k (idealSession w t)) (f t)) :
      Honest s mask n (.session p k) ((s.passes m).mean f)

namespace Honest

variable {s : Sources} {mask : Masks I} {n : Nat} {tree : Plan I} {x : Score}

theorem toRun (h : Honest s mask n tree x) : HonestRun s mask tree x :=
  Honest.rec (motive := fun _count plan v (_proof) => HonestRun s mask plan v)
    (fun v => .finish v)
    (fun u k f _next ih => .draw u k f ih)
    (fun i d k f _ok _next ih => .issue i d k f ih)
    (fun p w k f _next ih => .session p w k f ih)
    h

/-- With the original IDs, the two-pass simulation is exact. -/
theorem fixedIDs (h : Honest s mask n tree x) :
    x = tree.run s (generated s mask) :=
  h.toRun.fixedIDs

/-- Only the simulation is run on the replaced identifier. XOR permutes
the entire uniform string, including for an adaptively chosen label. -/
private theorem replaceID (prg : Hiding s) (i : I) (d : Role) (k : Identifier → Plan I)
    (ok : (s.identifier d).eligible (fun z => simulate s (k (mask i d ^^^ z)))) :
    Close (generated s mask i d (simulate s ∘ k))
      ((s.identifier d).uniform.mean (simulate s ∘ k)) sampleCost :=
  let test := fun z => simulate s (k (mask i d ^^^ z))
  let eq := (idCoupling (mask i d)).equalMeans (s.identifier d).uniform.uniform
    (simulate s ∘ k)
  Eq.mp (congrArg (fun y => Close (generated s mask i d (simulate s ∘ k)) y sampleCost) eq)
    (prg.identifier d test ok)

theorem bound (prg : Hiding s) (h : Honest s mask n tree x) :
    Close x (simulate s tree) (n * sampleCost) :=
  Honest.rec (motive := fun count plan v (_proof) => Close v (simulate s plan) (count * sampleCost))
    (fun {n} v => Close.refl v (n * sampleCost))
    (fun u k _f _next ih => u.convex (g := simulate s ∘ k) ih)
    (fun i d k _f ok _next ih =>
      chargeSample (s.seeds.convex
        (g := fun r => simulate s (k (mask i d ^^^ Generator.identifier d r))) ih)
        (replaceID (mask := mask) prg i d k ok))
    (fun {_n m} _p w k _f _next ih =>
      (sessionCoupling w).closeMeans (s.passes m) (test := simulate s ∘ k) ih)
    h

end Honest
end PetitionPrivacy.PTZ4
