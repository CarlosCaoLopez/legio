/-
  Sumar la cobertura de muchas piezas en una rejilla por hilo, con enteros de 64 bits que dan la vuelta.

  Una pieza es lo que suma en cada casilla. Un hilo las va sumando a la suya; al final se suman las rejillas y, por
  filas, se acumulan las diferencias.

  1. `reparto_ok`  Cualquier reparto de las piezas entre hilos, en cualquier orden, deja la rejilla de sumarlas en serie.
  2. `cabe_ok`     Si cada pieza cubre entre -C y C en un píxel y `piezas * C < 2^63`, leer el total como entero con
                   signo da la suma de verdad, aunque por el camino se haya dado la vuelta.

  El C comprueba el número de piezas (2^30). Que cada una cubra como mucho `C = 2^32` y unas unidades de redondeo sale
  de que es convexa; el redondeo del `double` no está demostrado, y por eso sobra el doble de sitio. Lean 4.35.0, sin Mathlib.
-/
namespace Tinta

/-- Lo que hay en una casilla tras sumar unas piezas. -/
def suma {P : Type} (f : P → BitVec 64) (l : List P) : BitVec 64 := l.foldr (fun p s => f p + s) 0

theorem suma_mas {P : Type} (f : P → BitVec 64) (a b : List P) : suma f (a ++ b) = suma f a + suma f b := by
  induction a with
  | nil => simp [suma]
  | cons p a ih => simp only [suma, List.cons_append, List.foldr_cons] at *; rw [ih, BitVec.add_assoc]

theorem suma_perm {P : Type} (f : P → BitVec 64) {a b : List P} (h : a.Perm b) : suma f a = suma f b := by
  induction h with
  | nil => rfl
  | cons p _ ih => simp only [suma, List.foldr_cons] at *; rw [ih]
  | swap p q l => simp only [suma, List.foldr_cons]; rw [← BitVec.add_assoc, ← BitVec.add_assoc, BitVec.add_comm (f q)]
  | trans _ _ h1 h2 => exact h1.trans h2

/-- **Repartir no cambia ni un bit**: `hilos` son las piezas de cada uno, `l` las de la página. -/
theorem reparto_ok {P C : Type} (f : C → P → BitVec 64) (hilos : List (List P)) (l : List P) (h : hilos.flatten.Perm l) (c : C) :
    (hilos.map (suma (f c))).foldr (· + ·) 0 = suma (f c) l := by
  rw [← suma_perm (f c) h]; clear h
  induction hilos with
  | nil => rfl
  | cons x xs ih => rw [List.map_cons, List.foldr_cons, ih, List.flatten_cons, suma_mas]

/-- Lo mismo tras acumular: la cobertura de un píxel es la suma de sus diferencias `cs`, en el orden que sea. -/
theorem acumula_ok {P C : Type} (f : C → P → BitVec 64) (cs : List C) (l : List P) :
    suma (fun c => suma (f c) l) cs = suma (fun p => suma (fun c => f c p) cs) l := by
  induction l with
  | nil => induction cs with
    | nil => rfl
    | cons c cs ih => simp only [suma, List.foldr_cons, List.foldr_nil] at *; rw [ih]; rfl
  | cons p l ih =>
    have e : suma (fun c => suma (f c) (p :: l)) cs = suma (fun c => f c p) cs + suma (fun c => suma (f c) l) cs := by
      clear ih
      induction cs with
      | nil => rfl
      | cons c cs ih =>
        have e1 : ∀ g : C → BitVec 64, suma g (c :: cs) = g c + suma g cs := fun _ => rfl
        have e2 : suma (f c) (p :: l) = f c p + suma (f c) l := rfl
        rw [e1, e1, e1, ih, e2]; ac_rfl
    rw [e, ih]; rfl

/-- La suma de verdad, en enteros. -/
def total {P : Type} (v : P → Int) (l : List P) : Int := l.foldr (fun p s => v p + s) 0

theorem suma_total {P : Type} (v : P → Int) (l : List P) : suma (fun p => BitVec.ofInt 64 (v p)) l = BitVec.ofInt 64 (total v l) := by
  induction l with
  | nil => rfl
  | cons p l ih => simp only [suma, total, List.foldr_cons] at *; rw [ih, BitVec.ofInt_add]

theorem total_cota {P : Type} (v : P → Int) (C : Int) (l : List P) (h : ∀ p ∈ l, -C ≤ v p ∧ v p ≤ C) :
    -(l.length * C) ≤ total v l ∧ total v l ≤ l.length * C := by
  induction l with
  | nil => simp [total]
  | cons p l ih =>
    have h1 := h p (List.mem_cons_self ..)
    have h2 := ih fun q hq => h q (List.mem_cons_of_mem _ hq)
    have e : ((p :: l).length : Int) * C = l.length * C + C := by
      rw [List.length_cons, Int.natCast_add, Int.add_mul]; simp
    have e2 : total v (p :: l) = v p + total v l := rfl
    rw [e, e2]; omega

/-- **El total cabe**: con pocas piezas, leerlo con signo da la suma exacta. -/
theorem cabe_ok {P : Type} (v : P → Int) (C : Int) (l : List P) (h : ∀ p ∈ l, -C ≤ v p ∧ v p ≤ C) (hn : l.length * C < 2 ^ 63) :
    (suma (fun p => BitVec.ofInt 64 (v p)) l).toInt = total v l := by
  have hc := total_cota v C l h
  rw [suma_total, BitVec.toInt_ofInt]
  apply Int.bmod_eq_of_le <;> omega

/-- Con los números del C: 2^30 piezas de hasta 2^32 + 2^20 unidades. -/
theorem cabe_c : (2 ^ 30 : Int) * (2 ^ 32 + 2 ^ 20) < 2 ^ 63 := by decide

end Tinta
#print axioms Tinta.reparto_ok
#print axioms Tinta.acumula_ok
#print axioms Tinta.cabe_ok
#print axioms Tinta.cabe_c
