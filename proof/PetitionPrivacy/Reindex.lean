/-!
A uniform finite tape may be renamed by a bijection. The maps here
are constructive, including on the subset accepted by any given test.
-/

namespace PetitionPrivacy

structure Reindex (α β : Type) where
  forward : α → β
  backward : β → α
  left : ∀ x, backward (forward x) = x
  right : ∀ y, forward (backward y) = y

abbrev Permutation (α : Type) := Reindex α α

namespace Reindex

variable {α β γ δ : Type}

def identity (α : Type) : Permutation α :=
  ⟨id, id, fun _ => rfl, fun _ => rfl⟩

def reverse (e : Reindex α β) : Reindex β α :=
  ⟨e.backward, e.forward, e.right, e.left⟩

def thenDo (e : Reindex α β) (f : Reindex β γ) : Reindex α γ where
  forward x := f.forward (e.forward x)
  backward z := e.backward (f.backward z)
  left x := (congrArg e.backward (f.left (e.forward x))).trans (e.left x)
  right z := (congrArg f.forward (e.right (f.backward z))).trans (f.right z)

/-- The second permutation may depend on the original first draw.
Recover that draw before undoing the second permutation. -/
def triangular (e : Reindex α β) (f : α → Reindex γ δ) :
    Reindex (α × γ) (β × δ) where
  forward x := (e.forward x.1, (f x.1).forward x.2)
  backward y := (e.backward y.1, (f (e.backward y.1)).backward y.2)
  left x := Prod.ext (e.left x.1)
    ((congrArg (fun a => (f a).backward ((f x.1).forward x.2)) (e.left x.1)).trans
      ((f x.1).left x.2))
  right y := Prod.ext (e.right y.1) ((f (e.backward y.1)).right y.2)

def pair (e : Reindex α β) (f : Reindex γ δ) : Reindex (α × γ) (β × δ) :=
  triangular e (fun _ => f)

def each {ι : Type} (e : ι → Reindex α β) : Reindex (ι → α) (ι → β) where
  forward x i := (e i).forward (x i)
  backward y i := (e i).backward (y i)
  left x := funext fun i => (e i).left (x i)
  right y := funext fun i => (e i).right (y i)

/-- Two full coordinate systems which agree on the fixed part also
give a change of coordinates on each fiber. -/
def fiber (e : Reindex (α × β) (α × γ))
    (fixed : ∀ a b, (e.forward (a, b)).1 = a) (a : α) : Reindex β γ where
  forward b := (e.forward (a, b)).2
  backward c := (e.backward (a, c)).2
  left b :=
    let eq : (a, (e.forward (a, b)).2) = e.forward (a, b) :=
      Prod.ext (fixed a b).symm rfl
    congrArg Prod.snd ((congrArg e.backward eq).trans (e.left (a, b)))
  right c :=
    let x := e.backward (a, c)
    let h : x.1 = a := (fixed x.1 x.2).symm.trans (congrArg Prod.fst (e.right (a, c)))
    let eq : (a, x.2) = x := Prod.ext h.symm rfl
    congrArg Prod.snd ((congrArg e.forward eq).trans (e.right (a, c)))

end Reindex

/-- A complete, pointwise coupling of two experiments on uniform tapes. -/
structure Coupling {α β V : Type} (real : α → V) (sim : β → V) where
  coins : Reindex α β
  agrees : ∀ x, real x = sim (coins.forward x)

namespace Coupling

variable {α β V W : Type} {real : α → V} {sim : β → V}

def post (c : Coupling real sim) (f : V → W) : Coupling (f ∘ real) (f ∘ sim) :=
  ⟨c.coins, fun x => congrArg f (c.agrees x)⟩

/-- Compare two experiments directly when the simulated observations agree. -/
def through {γ : Type} {other : γ → V} {sim' : β → V}
    (a : Coupling real sim) (b : Coupling other sim') (same : sim = sim') :
    Coupling real other :=
  ⟨a.coins.thenDo b.coins.reverse, fun x =>
    let y := a.coins.forward x
    (a.agrees x).trans ((congrFun same y).trans
      ((congrArg sim' (b.coins.right y).symm).trans (b.agrees (b.coins.backward y)).symm))⟩

def event (c : Coupling real sim) (accept : V → Prop) :
    Reindex {x // accept (real x)} {y // accept (sim y)} where
  forward x := ⟨c.coins.forward x.val, (c.agrees x.val) ▸ x.property⟩
  backward y :=
    let eq := (c.agrees (c.coins.backward y.val)).trans
      (congrArg sim (c.coins.right y.val))
    ⟨c.coins.backward y.val, eq.symm ▸ y.property⟩
  left x := Subtype.ext (c.coins.left x.val)
  right y := Subtype.ext (c.coins.right y.val)

end Coupling

/-- Only permutation invariance of the uniform mean is needed for
exact simulation. `S` may, for example, contain acceptance probabilities. -/
structure Uniform (Ω S : Type) where
  mean : (Ω → S) → S
  reindex : ∀ (e : Permutation Ω) (f : Ω → S), mean (f ∘ e.forward) = mean f

theorem Coupling.equalMeans {Ω V S : Type} {real sim : Ω → V}
    (c : Coupling real sim) (u : Uniform Ω S) (test : V → S) :
    u.mean (test ∘ real) = u.mean (test ∘ sim) :=
  (congrArg u.mean (funext (fun x => congrArg test (c.agrees x)))).trans
    (u.reindex c.coins (test ∘ sim))

end PetitionPrivacy
