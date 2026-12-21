import PetitionPrivacy.Domain
import PetitionPrivacy.Record

/-!
The ideal pass after replacing *unopened* generators and extending
bounded samplers. Fix all independent verifier coins for this pass.
The wire encoder and verifier checks may be any public postprocessing.
-/

namespace PetitionPrivacy.PTZ4

variable {m : Mode}

abbrev OpenSeeds := Query → Seed
abbrev HiddenRecords (m : Mode) := Fin hidden → Record m

/-- All operations available on the public claim, keys and challenges.
`terms` evaluates (u.W, P(W)) using only one opened row.
The actual point generator and its sampler still run on every open seed.
A failed opening can be represented by `none`. -/
structure Public (m : Mode) where
  positions : Domain.Bytes
  scale : Lane → Scale
  terms : Query → (Column m → Field) → Local
  key : Key m

def Public.grid (p : Public m) : Geometry := Domain.grid p.positions

/-- A true trace and the algebraic obligations on its masked extensions.
The full terms live in the required degree spaces, including sum zero.
The hidden vectors need no privacy property. -/
structure Witness (p : Public m) where
  trace : Trace m
  full : Free m → Responses
  hiddenVectors : Free m → Responses → Fin hidden → VectorAt m
  locality : ∀ f q, p.grid.atQuery q (full f) =
    p.terms q ((p.grid.chart trace).val.forward f q)

def Witness.openings {p : Public m} (w : Witness p) : Reindex (Free m) (Open m) :=
  (p.grid.chart w.trace).val

theorem Witness.atCoset {p : Public m} (w : Witness p) (f : Free m)
    (q : Query) (c : Column m) :
    w.openings.forward f q c =
      Coeff.eval (Domain.power Domain.root
        (Domain.evaluationIndex (Domain.requested p.positions q)).val)
        (p.grid.polynomial w.trace f c) :=
  ((p.grid.chart w.trace).property f q c).trans
    (congrArg (fun z => Coeff.eval z (p.grid.polynomial w.trace f c))
      (Domain.atRequest p.positions q))

def respond (s : Lane → Scale) (t : Responses) : Permutation Responses :=
  Reindex.each fun l =>
    (Reindex.each fun i => Field.shift ((t l).1 i)).pair
      (Reindex.each fun i => (s l).times.thenDo (Field.shift ((t l).2 i)))

def respondAt (s : Lane → Scale) (t : Local) : Permutation Local :=
  Reindex.each fun l =>
    (Field.shift (t l).1).pair ((s l).times.thenDo (Field.shift (t l).2))

theorem evaluationCommutes (e : Geometry) (q : Query) (s : Lane → Scale) (t x : Responses) :
    e.atQuery q ((respond s t).forward x) =
      (respondAt s (e.atQuery q t)).forward (e.atQuery q x) :=
  funext fun l => Prod.ext (Coeff.add (e.point q) (t l).1 (x l).1)
    ((Coeff.addZeroSum (e.point q) (t l).2 (fun i => (s l).c * (x l).2 i)).trans
      (congrArg (Coeff.evalZeroSum (e.point q) (t l).2 + ·)
        (Coeff.scaleZeroSum (e.point q) (s l).c (x l).2)))

def Public.recover (p : Public m) (o : Open m) (b : Responses) (q : Query) : Local :=
  (respondAt p.scale (p.terms q (o q))).backward (p.grid.atQuery q b)

/-- Undo the two response equations locally. No data from an unopened
position is an argument to `recover`. -/
theorem recoverOpened {p : Public m} (w : Witness p) (f : Free m)
    (x : Responses) (q : Query) :
    p.recover (w.openings.forward f) ((respond p.scale (w.full f)).forward x) q =
      p.grid.atQuery q x :=
  let a := respondAt p.scale (p.terms q (w.openings.forward f q))
  let eq := (evaluationCommutes p.grid q p.scale (w.full f) x).trans
    (congrArg (fun z => (respondAt p.scale z).forward (p.grid.atQuery q x))
      (w.locality f q))
  (congrArg a.backward eq).trans (a.left (p.grid.atQuery q x))

def hiddenShift {p : Public m} (w : Witness p) (f : Free m) (x : Responses) :
    Permutation (HiddenRecords m) :=
  Reindex.each fun j => recordShift p.key (w.hiddenVectors f x j)

structure View (m : Mode) where
  unopened : HiddenRecords m
  opened : Query → Option (Record m)
  responses : Responses
  seeds : OpenSeeds
  vectors : Query → VectorAt m

def assemble (p : Public m) (u : HiddenRecords m) (b : Responses)
    (seeds : OpenSeeds) (v : Query → VectorAt m) : View m where
  unopened := u
  opened q := commitPoint p.key (v q) (seeds q)
  responses := b
  seeds := seeds
  vectors := v

/-- Left coordinates are the free trace rows, R and S, unused pads and
revealed seeds. Right coordinates are opened rows, B and F, transmitted
hidden records and the same revealed seeds. `freeRows = queries`. -/
abbrev Tape (m : Mode) := Free m × Responses × HiddenRecords m × OpenSeeds

def passCoins {p : Public m} (w : Witness p) : Permutation (Tape m) :=
  w.openings.triangular fun f =>
    (respond p.scale (w.full f)).triangular fun x =>
      (hiddenShift w f x).pair (Reindex.identity OpenSeeds)

def idealPass {p : Public m} (w : Witness p) (t : Tape m) : View m :=
  let (f, x, pads, seeds) := t
  assemble p ((hiddenShift w f x).forward pads)
    ((respond p.scale (w.full f)).forward x) seeds
    (fun q => (w.openings.forward f q, p.grid.atQuery q x))

def simulatePass (p : Public m) (t : Tape m) : View m :=
  let (o, b, records, seeds) := t
  assemble p records b seeds (fun q => (o q, p.recover o b q))

def passCoupling {p : Public m} (w : Witness p) :
    Coupling (idealPass w) (simulatePass p) where
  coins := passCoins w
  agrees t :=
    let (f, x, pads, seeds) := t
    congrArg (assemble p ((hiddenShift w f x).forward pads)
      ((respond p.scale (w.full f)).forward x) seeds)
      (funext fun q => Prod.ext rfl (recoverOpened w f x q).symm)

abbrev SessionTape (m : Mode) := Fin passes → Tape m
abbrev SessionView (m : Mode) := Fin passes → View m
abbrev Challenges (m : Mode) := Fin passes → Public m

def idealSession {p : Challenges m} (w : ∀ i, Witness (p i))
    (t : SessionTape m) : SessionView m :=
  fun i => idealPass (w i) (t i)

def simulateSession (p : Challenges m) (t : SessionTape m) : SessionView m :=
  fun i => simulatePass (p i) (t i)

/-- Any public serialization, verification or early stop can be applied
to this coupling with `Coupling.post`. Both passes have fresh tapes. -/
def sessionCoupling {p : Challenges m} (w : ∀ i, Witness (p i)) :
    Coupling (idealSession w) (simulateSession p) where
  coins := Reindex.each fun i => passCoins (w i)
  agrees t := funext fun i => (passCoupling (w i)).agrees (t i)

def idCoupling (mask : Identifier) :
    Coupling (fun r => mask ^^^ r) (id : Identifier → Identifier) :=
  ⟨xorMask mask, fun _ => rfl⟩

end PetitionPrivacy.PTZ4
