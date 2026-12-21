/-
  Oclusión demostrada para un rasterizador por teselas.
  Demuestra que se puede saltar lo tapado y lo que cae fuera de la tesela,
  y genera las condiciones en C (nucleo.h) a partir de lo demostrado. Lean 4.35.0, sin Mathlib.
  Uso:  lean Oclusion.lean                      (comprueba las demostraciones)
        lean --run Oclusion.lean     (escribe nucleo.h)
-/

/-! ## 1. Mini lenguaje: lo que se demuestra es lo mismo que se imprime en C -/

inductive Var | tx0 | ty0 | tx1 | ty1 | ox0 | oy0 | ox1 | oy1

inductive IExp
  | v (x : Var) | max (a b : IExp) | min (a b : IExp)

inductive BExp
  | le (a b : IExp) | lt (a b : IExp) | opaco | and (a b : BExp)

/-- Rectángulo semiabierto: x0 ≤ x < x1, y0 ≤ y < y1. -/
structure Rect where
  (x0 y0 x1 y1 : Int)

structure Op (Color : Type) where
  r : Rect
  color : Color
  opaco : Bool

def Var.eval (t o : Rect) : Var → Int
  | tx0 => t.x0 | ty0 => t.y0 | tx1 => t.x1 | ty1 => t.y1
  | ox0 => o.x0 | oy0 => o.y0 | ox1 => o.x1 | oy1 => o.y1

def IExp.eval (t o : Rect) : IExp → Int
  | v x => x.eval t o
  | max a b => if a.eval t o < b.eval t o then b.eval t o else a.eval t o
  | min a b => if a.eval t o < b.eval t o then a.eval t o else b.eval t o

def leI (a b : Int) : Bool := decide (a ≤ b)
def ltI (a b : Int) : Bool := decide (a < b)
@[simp] theorem leI_iff (a b : Int) : leI a b = true ↔ a ≤ b := decide_eq_true_iff
@[simp] theorem ltI_iff (a b : Int) : ltI a b = true ↔ a < b := decide_eq_true_iff

def BExp.eval (t o : Rect) (op : Bool) : BExp → Bool
  | le a b => leI (a.eval t o) (b.eval t o)
  | lt a b => ltI (a.eval t o) (b.eval t o)
  | opaco => op
  | and a b => a.eval t o op && b.eval t o op

/-! ## 2. Las condiciones que usará el C -/

open Var IExp BExp in
/-- La operación es opaca y cubre toda la tesela. -/
def cubreE : BExp :=
  and opaco (and (and (le (v ox0) (v tx0)) (le (v oy0) (v ty0)))
                 (and (le (v tx1) (v ox1)) (le (v ty1) (v oy1))))

open Var IExp BExp in
/-- La operación toca la tesela. -/
def tocaE : BExp :=
  and (and (lt (v ox0) (v tx1)) (lt (v tx0) (v ox1)))
      (and (lt (v oy0) (v ty1)) (lt (v ty0) (v oy1)))

open Var in def rx0E := IExp.max (.v ox0) (.v tx0)
open Var in def ry0E := IExp.max (.v oy0) (.v ty0)
open Var in def rx1E := IExp.min (.v ox1) (.v tx1)
open Var in def ry1E := IExp.min (.v oy1) (.v ty1)

/-! ## 3. Qué significa dibujar -/

variable {C : Type}

def dentro (r : Rect) (x y : Int) : Prop :=
  r.x0 ≤ x ∧ x < r.x1 ∧ r.y0 ≤ y ∧ y < r.y1

instance (r : Rect) (x y : Int) : Decidable (dentro r x y) := by
  unfold dentro; infer_instance

/-- Efecto de una operación en un píxel. `mezcla` es CUALQUIER función. -/
def pinta (mezcla : C → C → C) (x y : Int) (viejo : C) (o : Op C) : C :=
  if dentro o.r x y then (if o.opaco then o.color else mezcla o.color viejo) else viejo

/-- Especificación: ejecutar todas las operaciones en orden. -/
def dibuja (mezcla : C → C → C) (x y : Int) (fondo : C) (ops : List (Op C)) : C :=
  ops.foldl (pinta mezcla x y) fondo

def cubre (t : Rect) (o : Op C) : Bool := cubreE.eval t o.r o.opaco
def toca (t : Rect) (o : Op C) : Bool := tocaE.eval t o.r o.opaco
def recorta (t : Rect) (o : Op C) : Op C :=
  { o with r := ⟨rx0E.eval t o.r, ry0E.eval t o.r, rx1E.eval t o.r, ry1E.eval t o.r⟩ }

/-- Búsqueda hacia atrás de la última operación que tapa la tesela. -/
def inicio (t : Rect) (ops : List (Op C)) : Nat → Nat
  | 0 => 0
  | k + 1 => match ops[k]? with
    | some o => if cubre t o then k else inicio t ops k
    | none => inicio t ops k

/-- Lo que ejecuta el C en cada tesela. -/
def rapido (t : Rect) (ops : List (Op C)) : List (Op C) :=
  ((ops.drop (inicio t ops ops.length)).filter (toca t)).map (recorta t)

/-! ## 4. Demostraciones -/

theorem pinta_cubre (m : C → C → C) {t : Rect} {x y : Int} (h : dentro t x y)
    {o : Op C} (hc : cubre t o = true) (c : C) : pinta m x y c o = o.color := by
  simp only [cubre, cubreE, BExp.eval, IExp.eval, Var.eval, Bool.and_eq_true, leI_iff] at hc
  have : dentro o.r x y := by unfold dentro at *; omega
  simp [pinta, this, hc.1]

theorem pinta_no_toca (m : C → C → C) {t : Rect} {x y : Int} (h : dentro t x y)
    {o : Op C} (hn : toca t o = false) (c : C) : pinta m x y c o = c := by
  have : ¬ dentro o.r x y := by
    intro hd
    have : toca t o = true := by
      simp only [toca, tocaE, BExp.eval, IExp.eval, Var.eval, Bool.and_eq_true, ltI_iff]
      unfold dentro at *; omega
    simp [this] at hn
  simp [pinta, this]

theorem pinta_recorta (m : C → C → C) {t : Rect} {x y : Int} (h : dentro t x y)
    (o : Op C) (c : C) : pinta m x y c (recorta t o) = pinta m x y c o := by
  have : dentro (recorta t o).r x y ↔ dentro o.r x y := by
    simp only [dentro, recorta, rx0E, ry0E, rx1E, ry1E, IExp.eval, Var.eval] at *
    repeat' split
    all_goals omega
  simp only [pinta, this]; rfl

theorem inicio_ok (t : Rect) (ops : List (Op C)) (n : Nat) :
    inicio t ops n = 0 ∨ ∃ o, ops[inicio t ops n]? = some o ∧ cubre t o = true := by
  induction n with
  | zero => exact Or.inl rfl
  | succ k ih =>
    unfold inicio
    split
    · rename_i o ho
      split
      · rename_i hc; exact Or.inr ⟨o, ho, hc⟩
      · exact ih
    · exact ih

theorem salta_tapado (m : C → C → C) {t : Rect} {x y : Int} (h : dentro t x y)
    (fondo : C) (ops : List (Op C)) (n : Nat) :
    dibuja m x y fondo (ops.drop (inicio t ops n)) = dibuja m x y fondo ops := by
  rcases inicio_ok t ops n with h0 | ⟨o, ho, hc⟩
  · simp [h0]
  · generalize inicio t ops n = k at *
    obtain ⟨hk, rfl⟩ := List.getElem?_eq_some_iff.mp ho
    conv => rhs; rw [← List.take_append_drop k ops]
    unfold dibuja
    rw [List.foldl_append, List.drop_eq_getElem_cons hk]
    simp only [List.foldl_cons, pinta_cubre m h hc]

theorem salta_fuera (m : C → C → C) {t : Rect} {x y : Int} (h : dentro t x y)
    (ops : List (Op C)) (fondo : C) :
    dibuja m x y fondo ((ops.filter (toca t)).map (recorta t)) = dibuja m x y fondo ops := by
  induction ops generalizing fondo with
  | nil => rfl
  | cons o os ih =>
    unfold dibuja at *
    cases ht : toca t o with
    | true => simp [ht, ih, pinta_recorta m h]
    | false => simp [ht, ih, pinta_no_toca m h ht]

/-- TEOREMA PRINCIPAL: en todo píxel de la tesela, para cualquier fondo, cualquier
    lista de operaciones y cualquier mezcla, el camino rápido da el mismo color. -/
theorem rapido_correcto (m : C → C → C) {t : Rect} {x y : Int} (h : dentro t x y)
    (fondo : C) (ops : List (Op C)) :
    dibuja m x y fondo (rapido t ops) = dibuja m x y fondo ops := by
  unfold rapido
  rw [salta_fuera m h, salta_tapado m h]

/-! ## 5. Generación de C -/

def Var.toC : Var → String
  | tx0 => "t.x0" | ty0 => "t.y0" | tx1 => "t.x1" | ty1 => "t.y1"
  | ox0 => "o->r.x0" | oy0 => "o->r.y0" | ox1 => "o->r.x1" | oy1 => "o->r.y1"

def IExp.toC : IExp → String
  | v x => x.toC
  | max a b => s!"({a.toC} < {b.toC} ? {b.toC} : {a.toC})"
  | min a b => s!"({a.toC} < {b.toC} ? {a.toC} : {b.toC})"

def BExp.toC : BExp → String
  | le a b => s!"({a.toC} <= {b.toC})"
  | lt a b => s!"({a.toC} < {b.toC})"
  | opaco => "o->opaco"
  | and a b => s!"({a.toC} && {b.toC})"

def main : IO Unit := IO.FS.writeFile "nucleo.h" s!"/* GENERADO por Oclusion.lean. No editar. */
#ifndef NUCLEO_H
#define NUCLEO_H
#include <stddef.h>
#include <stdint.h>
typedef struct \{ int32_t x0, y0, x1, y1; } Rect;
typedef struct \{ Rect r; uint32_t color; uint8_t opaco; } Op;
typedef void (*Relleno)(void *ctx, Rect r, const Op *o);

static inline int cubre(Rect t, const Op *o) \{ return {cubreE.toC}; }
static inline int toca(Rect t, const Op *o) \{ return {tocaE.toC}; }
static inline Rect recorta(Rect t, const Op *o) \{
  return (Rect)\{ {rx0E.toC}, {ry0E.toC},
                 {rx1E.toC}, {ry1E.toC} };
}

/* inicio(): última operación opaca que tapa la tesela, o 0 */
static inline size_t inicio(Rect t, const Op *ops, size_t n) \{
  while (n > 0) \{ n--; if (cubre(t, &ops[n])) return n; }
  return 0;
}

/* rapido(): dibuja una tesela */
static inline void tesela(Rect t, const Op *ops, size_t n, Relleno f, void *ctx) \{
  for (size_t i = inicio(t, ops, n); i < n; i++)
    if (toca(t, &ops[i])) f(ctx, recorta(t, &ops[i]), &ops[i]);
}
#endif"

#print axioms rapido_correcto
