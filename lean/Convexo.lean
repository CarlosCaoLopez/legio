/-
  Recortes convexos por teselas: basta con mirar las cuatro esquinas.

  `dentro_ok`   Las cuatro esquinas dentro del polígono convexo ⇒ toda la tesela dentro: ese recorte no se evalúa.
  `fuera_ok`    Las cuatro esquinas fuera de un mismo lado ⇒ toda la tesela fuera: ese recorte (y todo lo que se
                pinte después con él) no se evalúa.
  Solo quedan los recortes cuyo borde cruza la tesela. Coordenadas enteras (coma fija): en C, `int64_t` con el
  rango comprobado antes. Lean 4.35.0, sin Mathlib.
-/
namespace Convexo

/-- Una función lineal en un rectángulo no pasa de lo que vale en alguna esquina. -/
theorem lineal_ok {a b c x0 x1 y0 y1 x y : Int}
    (h00 : a * x0 + b * y0 ≤ c) (h10 : a * x1 + b * y0 ≤ c)
    (h01 : a * x0 + b * y1 ≤ c) (h11 : a * x1 + b * y1 ≤ c)
    (hx0 : x0 ≤ x) (hx1 : x ≤ x1) (hy0 : y0 ≤ y) (hy1 : y ≤ y1) : a * x + b * y ≤ c := by
  have hx : a * x ≤ a * x0 ∨ a * x ≤ a * x1 := by
    rcases Int.le_total 0 a with h | h
    · exact .inr (Int.mul_le_mul_of_nonneg_left hx1 h)
    · exact .inl (Int.mul_le_mul_of_nonpos_left h hx0)
  have hy : b * y ≤ b * y0 ∨ b * y ≤ b * y1 := by
    rcases Int.le_total 0 b with h | h
    · exact .inr (Int.mul_le_mul_of_nonneg_left hy1 h)
    · exact .inl (Int.mul_le_mul_of_nonpos_left h hy0)
  rcases hx with hx | hx <;> rcases hy with hy | hy <;> omega

/-- Un lado: el semiplano `a·x + b·y ≤ c`. Un polígono convexo es la intersección de sus lados. -/
structure Lado where
  a : Int
  b : Int
  c : Int

def Lado.tiene (l : Lado) (x y : Int) : Prop := l.a * x + l.b * y ≤ l.c

def dentro (p : List Lado) (x y : Int) : Prop := ∀ l ∈ p, l.tiene x y

theorem dentro_ok (p : List Lado) {x0 x1 y0 y1 x y : Int}
    (h00 : dentro p x0 y0) (h10 : dentro p x1 y0) (h01 : dentro p x0 y1) (h11 : dentro p x1 y1)
    (hx0 : x0 ≤ x) (hx1 : x ≤ x1) (hy0 : y0 ≤ y) (hy1 : y ≤ y1) : dentro p x y :=
  fun l hl => lineal_ok (h00 l hl) (h10 l hl) (h01 l hl) (h11 l hl) hx0 hx1 hy0 hy1

theorem fuera_ok (p : List Lado) (l : Lado) (hl : l ∈ p) {x0 x1 y0 y1 x y : Int}
    (h00 : ¬ l.tiene x0 y0) (h10 : ¬ l.tiene x1 y0) (h01 : ¬ l.tiene x0 y1) (h11 : ¬ l.tiene x1 y1)
    (hx0 : x0 ≤ x) (hx1 : x ≤ x1) (hy0 : y0 ≤ y) (hy1 : y ≤ y1) : ¬ dentro p x y := by
  intro h
  have hk := h l hl
  unfold Lado.tiene at *
  have := lineal_ok (a := -l.a) (b := -l.b) (c := -l.c - 1) (x0 := x0) (x1 := x1) (y0 := y0) (y1 := y1)
    (by simp only [Int.neg_mul]; omega) (by simp only [Int.neg_mul]; omega)
    (by simp only [Int.neg_mul]; omega) (by simp only [Int.neg_mul]; omega) hx0 hx1 hy0 hy1
  simp only [Int.neg_mul] at this
  omega

end Convexo

#print axioms Convexo.dentro_ok
#print axioms Convexo.fuera_ok
