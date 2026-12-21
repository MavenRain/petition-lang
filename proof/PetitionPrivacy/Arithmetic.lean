import PetitionPrivacy.Profile

namespace PetitionPrivacy.PTZ4.Field

theorem mulAdd (x y z : Field) : x * (y + z) = x * y + x * z :=
  Fin.ext ((Nat.mul_mod_mod x.val (y.val + z.val) modulus).trans
    ((congrArg (· % modulus) (Nat.mul_add x.val y.val z.val)).trans
      (Nat.add_mod (x.val * y.val) (x.val * z.val) modulus)))

theorem addMul (x y z : Field) : (x + y) * z = x * z + y * z :=
  (Fin.mul_comm ..).trans ((mulAdd z x y).trans
    (congr (congrArg (fun u v : Field => u + v) (Fin.mul_comm z x)) (Fin.mul_comm z y)))

theorem swapAdd (x y z : Field) : x + (y + z) = y + (x + z) :=
  (assoc ..).trans ((congrArg (· + z) (comm x y)).trans (assoc ..).symm)

theorem swapMul (x y z : Field) : x * (y * z) = y * (x * z) :=
  (Fin.mul_assoc ..).symm.trans
    ((congrArg (· * z) (Fin.mul_comm x y)).trans (Fin.mul_assoc ..))

theorem interchange (a b c d : Field) : a + b + (c + d) = a + c + (b + d) :=
  (assoc ..).symm.trans ((congrArg (a + ·) (swapAdd b c d)).trans (assoc ..))

private theorem negUnique {y x : Field} (h : y + x = 0) : -x = y :=
  (Fin.add_zero _).symm.trans
    ((congrArg (-x + ·) h.symm).trans
      ((swapAdd ..).trans ((congrArg (y + ·) (cancel x)).trans (Fin.add_zero _))))

theorem negAdd (x y : Field) : -(x + y) = -x + -y :=
  negUnique ((interchange ..).trans
    ((congr (congrArg (fun u v : Field => u + v) (cancel x)) (cancel y)).trans
      (Fin.zero_add _)))

theorem negMul (x y : Field) : -(x * y) = x * -y :=
  negUnique ((mulAdd ..).symm.trans
    ((congrArg (x * ·) (cancel y)).trans (Fin.mul_zero _)))

theorem difference (x y : Field) : x + (-x + y) = y :=
  (shift x).right y

/-- One synthetic division step, with d = y - x. -/
theorem hornerStep (a b z x y : Field) :
    (a + x * b) + (-x + y) * (b + y * z) =
      a + y * (b + (-x + y) * z) :=
  let d := -x + y
  calc
    (a + x * b) + d * (b + y * z)
        = a + (x * b + (d * b + d * (y * z))) :=
      ((assoc ..).symm.trans (congrArg (fun v => a + (x * b + v)) (mulAdd ..)))
    _ = a + (x * b + d * b + d * (y * z)) := congrArg (a + ·) (assoc ..)
    _ = a + (y * b + y * (d * z)) :=
      congrArg (a + ·) (congr (congrArg (fun u v : Field => u + v)
        ((addMul ..).symm.trans (congrArg (· * b) (difference x y)))) (swapMul d y z))
    _ = a + y * (b + d * z) := congrArg (a + ·) (mulAdd ..).symm

end PetitionPrivacy.PTZ4.Field
