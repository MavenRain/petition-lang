import PetitionPrivacy.Arithmetic

/-! Field arithmetic for the evaluation domain in `src/zk_field.c`.
No general assumption about primality is needed for the point gaps. -/

namespace PetitionPrivacy.PTZ4.Domain

def power (x : Field) : Nat → Field
  | 0 => 1
  | n + 1 => power x n * x

theorem powerAdd (x : Field) (a : Nat) : ∀ b, power x (a + b) = power x a * power x b
  | 0 => (Fin.mul_one _).symm
  | b + 1 => (congrArg (· * x) (powerAdd x a b)).trans (Fin.mul_assoc ..)

theorem powerMul (x : Field) (a : Nat) : ∀ b, power x (a * b) = power (power x a) b
  | 0 => rfl
  | b + 1 => (powerAdd x (a * b) a).trans (congrArg (· * power x a) (powerMul x a b))

def square (x : Field) : Nat → Field
  | 0 => x
  | n + 1 =>
    let t := square x n
    t * t

theorem powerTwo (x : Field) : ∀ n, power x (2 ^ n) = square x n
  | 0 => Fin.one_mul x
  | n + 1 =>
    let h := powerTwo x n
    let eq : 2 ^ (n + 1) = 2 ^ n + 2 ^ n :=
      (Nat.pow_succ ..).trans (Nat.mul_two _)
    ((congrArg (power x) eq).trans (powerAdd x _ _)).trans
      (congr (congrArg (fun a b : Field => a * b) h) h)

theorem squarePower (x : Field) (n : Nat) : power (x * x) n = power x n * power x n :=
  let two : power x 2 = x * x := congrArg (· * x) (Fin.one_mul x)
  (congrArg (fun a => power a n) two.symm).trans
    ((powerMul x 2 n).symm.trans
      ((congrArg (power x) (Nat.two_mul n)).trans (powerAdd x n n)))

def root : Field := square (power 31 15) 11

theorem matchesHost : root = power 31 ((modulus - 1) / (2 * points)) :=
  ((powerMul 31 15 (2 ^ 11)).trans (powerTwo (power 31 15) 11)).symm

theorem halfway : power root (2 ^ 15) = -1 :=
  (powerTwo root 15).trans (of_decide_eq_true rfl : square root 15 = -1)

theorem period : power root (2 ^ 16) = 1 :=
  (powerTwo root 16).trans (of_decide_eq_true rfl : square root 16 = 1)

end PetitionPrivacy.PTZ4.Domain
