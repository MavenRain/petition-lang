import PetitionPrivacy.Powers

namespace PetitionPrivacy.PTZ4.Domain

structure UnitAt (x : Field) where
  inv : Field
  law : inv * x = 1

namespace UnitAt

variable {x y : Field}

def transport (u : UnitAt x) (eq : x = y) : UnitAt y :=
  ⟨u.inv, (congrArg (u.inv * ·) eq.symm).trans u.law⟩

def left (u : UnitAt (x * y)) : UnitAt x :=
  ⟨u.inv * y, (Fin.mul_assoc ..).trans
    ((congrArg (u.inv * ·) (Fin.mul_comm y x)).trans u.law)⟩

def right (u : UnitAt (x * y)) : UnitAt y :=
  ⟨u.inv * x, (Fin.mul_assoc ..).trans u.law⟩

def times (u : UnitAt x) (v : UnitAt y) : UnitAt (x * y) :=
  ⟨u.inv * v.inv, calc
    u.inv * v.inv * (x * y) = u.inv * (v.inv * (x * y)) := Fin.mul_assoc ..
    _ = u.inv * (x * (v.inv * y)) := congrArg (u.inv * ·) (Field.swapMul ..)
    _ = u.inv * x := (congrArg (fun a => u.inv * (x * a)) v.law).trans
      (congrArg (u.inv * ·) (Fin.mul_one _))
    _ = 1 := u.law⟩

def one : UnitAt 1 := ⟨1, rfl⟩
def minusOne : UnitAt (-1) := ⟨-1, rfl⟩
def minusTwo : UnitAt (-1 + -1) := ⟨1006632960, rfl⟩

theorem mulMinusOne (a : Field) : a * -1 = -a :=
  (Field.negMul ..).symm.trans (congrArg Neg.neg (Fin.mul_one a))

def neg (u : UnitAt x) : UnitAt (-x) :=
  (u.times minusOne).transport (mulMinusOne x)

def opposite (a b : Field) (u : UnitAt (-a + b)) : UnitAt (-b + a) :=
  let eq : (-1 : Field) * -1 = 1 := rfl
  let dbl : - -a = a := calc
    - -a = -a * -1 := (mulMinusOne _).symm
    _ = a * -1 * -1 := congrArg (· * -1) (mulMinusOne a).symm
    _ = a * (-1 * -1) := Fin.mul_assoc ..
    _ = a := (congrArg (a * ·) eq).trans (Fin.mul_one _)
  u.neg.transport ((Field.negAdd ..).trans
    ((congrArg (· + -b) dbl).trans (Field.comm ..)))

/-- From an inverse for x² - 1 obtain inverses for both x - 1 and x + 1. -/
def factors (a : Field) (u : UnitAt (-1 + a * a)) :
    UnitAt (-1 + a) × UnitAt (1 + a) :=
  let h : (-1 + a) * (1 + a) = -1 + a * a := calc
    (-1 + a) * (1 + a)
        = (-1 + a) * 1 + (-1 + a) * a := Field.mulAdd ..
    _ = -1 + a + (-1 * a + a * a) :=
      congr (congrArg (fun z w : Field => z + w) (Fin.mul_one _)) (Field.addMul ..)
    _ = -1 + a + (-a + a * a) :=
      congrArg (fun z => -1 + a + (z + a * a)) ((Fin.mul_comm ..).trans (mulMinusOne _))
    _ = -1 + (a + (-a + a * a)) := (Field.assoc ..).symm
    _ = -1 + a * a := congrArg (-1 + ·) (Field.difference ..)
  let prod := u.transport h.symm
  (prod.left, prod.right)

end UnitAt

end PetitionPrivacy.PTZ4.Domain
