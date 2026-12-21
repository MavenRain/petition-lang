import PetitionPrivacy.Interaction
import PetitionPrivacy.Failures

/-!
Conditional honest-verifier privacy. Each source, public tree and
refinement is fixed before the conclusion. The two private runs in
the comparison can have different masks, traces and probability spaces.
-/

namespace PetitionPrivacy.PTZ4

/-- Interface to the implementation and probability model. All scores
are for one fixed observer, including its entire adaptive environment.

1. The unopened point experiments differ only at fresh generator slots.
2. Couple finite sampling and its extension. On every outcome they
   agree on the observer bit or exhibit one of the named failures.
3. The extended run is a sequence of true sessions with genuine IDs.

No numerical bound on these three differences is an input. -/
structure Refinement {I : Type} (s : Sources) (tree : Plan I) (idealHost : Score) where
  Ω : Type
  joint : Probability Ω
  finite : Event Ω
  extended : Event Ω
  failures : Failures s joint
  masks : Masks I
  points : PointExperiment s Budget.unopened idealHost (joint.mass finite)
  agree : ∀ w, (finite w ↔ extended w) ∨ Exhausted failures w
  honest : Honest s masks Budget.ids tree (joint.mass extended)

variable {I : Type} {s : Sources} {tree : Plan I} {x y : Score}

def Below (a b : Score) (bits : Fin 1025) : Prop :=
  ∃ loss, Close a b loss ∧ loss < unitCost bits

theorem simulation (prg : Hiding s) (opened : OpenTest s) (r : Refinement s tree x) :
    Close x (simulate s tree) Budget.total :=
  ((r.points.bound prg).trans (r.failures.bound prg opened r.agree)).trans
    (r.honest.bound prg)

theorem idealHostPrivacy (prg : Hiding s) (opened : OpenTest s)
    (left : Refinement s tree x) (right : Refinement s tree y) :
    Below x (simulate s tree) 197 ∧ Below x y 196 :=
  let first := simulation prg opened left
  let second := simulation prg opened right
  ⟨⟨Budget.total, first, Nat.lt_of_le_of_lt Budget.fits.1 Budget.fits.2.1⟩,
   ⟨Budget.total + Budget.total, first.trans second.symm, Budget.fits.2.2⟩⟩

/-- Host cost covers the joint lifetime tape, including the private
draws and verifier coins. It is paid once per real experiment. -/
structure Run {I : Type} (s : Sources) (tree : Plan I) (actual : Score) (host : Nat) where
  idealHost : Score
  randomness : Close actual idealHost host
  refinement : Refinement s tree idealHost

variable {hx hy : Nat}

theorem hostSimulation (prg : Hiding s) (opened : OpenTest s) (run : Run s tree x hx) :
    Close x (simulate s tree) (hx + Budget.total) :=
  run.randomness.trans (simulation prg opened run.refinement)

theorem privacy192 (prg : Hiding s) (opened : OpenTest s)
    (run : Run s tree x hx) (host : hx ≤ unitCost 194) :
    Below x (simulate s tree) 192 :=
  ⟨hx + Budget.total, hostSimulation prg opened run,
    Nat.lt_of_le_of_lt (Nat.add_le_add_right host _) Budget.sufficient.1⟩

/-- The identical public tree enforces equal disclosures, including any
public failure, for the two executions. -/
theorem sameDisclosure192 (prg : Hiding s) (opened : OpenTest s)
    (left : Run s tree x hx) (right : Run s tree y hy)
    (hostLeft : hx ≤ unitCost 194) (hostRight : hy ≤ unitCost 194) :
    Below x y 192 :=
  ⟨(hx + Budget.total) + (hy + Budget.total),
   (hostSimulation prg opened left).trans (hostSimulation prg opened right).symm,
   Nat.lt_of_le_of_lt (Nat.add_le_add (Nat.add_le_add_right hostLeft _)
     (Nat.add_le_add_right hostRight _)) Budget.sufficient.2⟩

end PetitionPrivacy.PTZ4
