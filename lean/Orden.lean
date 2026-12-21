/-
  Paralelizar lo que se pinta en orden. Tres situaciones que cubren casi todo:
   * opacos encima unos de otros (mallas, planos): gana el ÚLTIMO; se une por máximo de orden;
   * muchos elementos del MISMO color opaco (puntos, tramas): es una unión, sin orden ni repeticiones;
   * recortes seguidos con un relleno tras cada uno: manda el PRIMER recorte que deja fuera el punto.
  Sin Mathlib. Lean 4.35.0.
-/
namespace Orden
variable {Obj Color : Type}

/-! ## Gana el último -/

/-- Pintar en orden, en un punto: `toca o = some c` si el objeto pinta `c` ahí. -/
def pinta (toca : Obj → Option Color) (l : List Obj) (fondo : Color) : Color :=
  l.foldl (fun c o => (toca o).getD c) fondo

/-- Lo que calcula cada hilo con su parte, sin conocer el fondo. -/
def ultimo (toca : Obj → Option Color) (l : List Obj) : Option Color :=
  l.foldl (fun c o => (toca o).or c) none

theorem ultimo_aux (toca : Obj → Option Color) (l : List Obj) (a : Option Color) :
    l.foldl (fun c o => (toca o).or c) a = (ultimo toca l).or a := by
  induction l generalizing a with
  | nil => simp [ultimo]
  | cons o os ih =>
    simp only [ultimo, List.foldl_cons]
    rw [ih, ih (a := (toca o).or none)]
    simp [Option.or_assoc]

/-- **Cada hilo pinta su trozo y se une después: el resultado es el de pintar en orden.** -/
theorem ultimo_append (toca : Obj → Option Color) (xs ys : List Obj) :
    ultimo toca (xs ++ ys) = (ultimo toca ys).or (ultimo toca xs) := by
  show (xs ++ ys).foldl _ _ = _
  rw [List.foldl_append, ultimo_aux]; rfl

theorem pinta_eq (toca : Obj → Option Color) (l : List Obj) (fondo : Color) :
    pinta toca l fondo = (ultimo toca l).getD fondo := by
  induction l generalizing fondo with
  | nil => rfl
  | cons o os ih =>
    have h : ultimo toca (o :: os) = (ultimo toca os).or (toca o) := by
      show os.foldl _ _ = _
      rw [ultimo_aux]; simp
    simp only [pinta, List.foldl_cons] at *
    rw [ih, h]
    cases ultimo toca os <;> simp

/-! ## Mismo color opaco: una unión -/

theorem mismo_color (dentro : Obj → Bool) (c : Color) (l : List Obj) (fondo : Color) :
    pinta (fun o => if dentro o then some c else none) l fondo
      = if l.any dentro then c else fondo := by
  induction l generalizing fondo with
  | nil => rfl
  | cons o os ih =>
    simp only [pinta, List.foldl_cons, List.any_cons] at *
    rw [ih]
    by_cases h1 : dentro o = true <;> by_cases h2 : os.any dentro = true <;> simp [h1, h2]

/-- El orden no importa: los hilos pueden marcar con OR según les llega. -/
theorem union_sin_orden (dentro : Obj → Bool) {xs ys : List Obj} (h : xs.Perm ys) :
    xs.any dentro = ys.any dentro := h.any_eq

/-! ## Recortes seguidos: manda el primero que excluye -/

/-- Recorte `k` (¿queda dentro el punto?) y color con que se pinta la página tras él. -/
def recorta (l : List (Bool × Color)) (s : Bool × Color) : Bool × Color :=
  l.foldl (fun s k => let v := s.1 && k.1; (v, if v then k.2 else s.2)) s

theorem recorta_cons (k : Bool × Color) (ks : List (Bool × Color)) (s : Bool × Color) :
    recorta (k :: ks) s = recorta ks (s.1 && k.1, if s.1 && k.1 then k.2 else s.2) := rfl

theorem recorta_muerto (l : List (Bool × Color)) (c : Color) : recorta l (false, c) = (false, c) := by
  induction l with
  | nil => rfl
  | cons k ks ih => rw [recorta_cons]; simpa using ih

/-- **Color final: el del último recorte antes del primero que deja fuera el punto.** Cada hilo busca
    ese primero en su trozo; el punto deja de costar en cuanto aparece. -/
theorem recorta_ok (l : List (Bool × Color)) (c : Color) :
    (recorta l (true, c)).2 = ((l.takeWhile (·.1)).getLast?.map (·.2)).getD c := by
  induction l generalizing c with
  | nil => rfl
  | cons k ks ih =>
    obtain ⟨v, kc⟩ := k
    rw [recorta_cons]
    cases v with
    | false => simp [recorta_muerto]
    | true =>
      simp only [Bool.and_self, ite_true, List.takeWhile_cons]
      rw [ih kc, List.getLast?_cons]
      cases (List.takeWhile (·.1) ks).getLast? <;> simp

end Orden
#print axioms Orden.ultimo_append
#print axioms Orden.pinta_eq
#print axioms Orden.mismo_color
#print axioms Orden.recorta_ok
