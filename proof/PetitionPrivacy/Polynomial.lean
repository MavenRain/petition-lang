import PetitionPrivacy.Arithmetic

namespace PetitionPrivacy.PTZ4

abbrev Coeff (n : Nat) := Fin n → Field

namespace Coeff

variable {n : Nat}

def tail (f : Coeff (n + 1)) : Coeff n := fun i => f i.succ

def cons (a : Field) (q : Coeff n) : Coeff (n + 1) :=
  Fin.cases (motive := fun (_i : Fin (n + 1)) => Field) a q

def split (n : Nat) : Reindex (Coeff (n + 1)) (Field × Coeff n) where
  forward f := (f 0, tail f)
  backward p := cons p.1 p.2
  left _f := funext (Fin.cases rfl (fun _i => rfl))
  right _p := Prod.ext rfl (funext fun _i => rfl)

def eval (x : Field) : {n : Nat} → Coeff n → Field
  | 0, _f => 0
  | _n + 1, f => f 0 + x * eval x (tail f)

theorem add (x : Field) : ∀ {n} (f g : Coeff n),
    eval x (fun i => f i + g i) = eval x f + eval x g
  | 0, _f, _g => (Fin.zero_add _).symm
  | _n + 1, f, g =>
    let h := (congrArg (x * ·) (add x (tail f) (tail g))).trans (Field.mulAdd ..)
    (congrArg (f 0 + g 0 + ·) h).trans (Field.interchange ..)

theorem scale (x c : Field) : ∀ {n} (f : Coeff n),
    eval x (fun i => c * f i) = c * eval x f
  | 0, _f => (Fin.mul_zero _).symm
  | _n + 1, f =>
    let h := (congrArg (x * ·) (scale x c (tail f))).trans (Field.swapMul ..)
    (congrArg (c * f 0 + ·) h).trans (Field.mulAdd ..).symm

def constant (f : ZeroSum) : Field :=
  -(f ⟨k - 1, of_decide_eq_true rfl⟩ + f ⟨2 * k - 1, of_decide_eq_true rfl⟩)

def evalZeroSum (x : Field) (f : ZeroSum) : Field :=
  constant f + x * eval x f

theorem addConstant (f g : ZeroSum) :
    constant (fun i => f i + g i) = constant f + constant g :=
  (congrArg (fun z : Field => -z)
    (Field.interchange (f ⟨k - 1, of_decide_eq_true rfl⟩)
      (g ⟨k - 1, of_decide_eq_true rfl⟩)
      (f ⟨2 * k - 1, of_decide_eq_true rfl⟩)
      (g ⟨2 * k - 1, of_decide_eq_true rfl⟩))).trans (Field.negAdd ..)

theorem scaleConstant (c : Field) (f : ZeroSum) :
    constant (fun i => c * f i) = c * constant f :=
  (congrArg (fun z : Field => -z) (Field.mulAdd c
    (f ⟨k - 1, of_decide_eq_true rfl⟩)
    (f ⟨2 * k - 1, of_decide_eq_true rfl⟩)).symm).trans (Field.negMul ..)

theorem addZeroSum (x : Field) (f g : ZeroSum) :
    evalZeroSum x (fun i => f i + g i) = evalZeroSum x f + evalZeroSum x g :=
  let h := (congrArg (x * ·) (add x f g)).trans (Field.mulAdd ..)
  (congr (congrArg (fun u v : Field => u + v) (addConstant f g)) h).trans
    (Field.interchange ..)

theorem scaleZeroSum (x c : Field) (f : ZeroSum) :
    evalZeroSum x (fun i => c * f i) = c * evalZeroSum x f :=
  let h := (congrArg (x * ·) (scale x c f)).trans (Field.swapMul ..)
  (congr (congrArg (fun u v : Field => u + v) (scaleConstant c f)) h).trans
    (Field.mulAdd ..).symm

end Coeff
end PetitionPrivacy.PTZ4
