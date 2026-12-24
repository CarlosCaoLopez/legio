/-
  Recortes con cualquier contorno de rectas, cóncavos incluidos, por teselas: cuántas vueltas da el contorno alrededor de un punto.

  `misma_ok`      Si a cada lado lo separa una recta de los puntos `p` y `q`, el contorno da las mismas vueltas alrededor de los dos.
  `tesela_ok`     Dentro de un disco basta con que cada lado esté más lejos del centro que su radio, o que `p` y `q` caigan en el
                  mismo semiplano de ese lado. Con todos los lados lejos, la tesela entera está dentro o entera fuera: vale con mirar
                  el centro. Con uno solo cerca, el contorno es ahí un semiplano: vale con mirar un punto de cada parte.
  `lejos_ok`      Si una recta separa el punto de todos los vértices, no da ninguna vuelta: está fuera.
  `horizontal_ok` Un lado horizontal no cuenta: da igual que esté o no en la lista.
  Las reglas «no nulo» y «par-impar» solo miran el número de vueltas, así que esto vale para las dos y para contornos que se cruzan.

  Lo que NO dice: que las cuentas en `float` del C respeten las desigualdades (hay márgenes puestos a mano). Coordenadas enteras
  (coma fija). Lean 4.35.0, sin Mathlib.
-/
import Disco
namespace Vueltas

structure Pt where
  x : Int
  y : Int

/-- 1 si el lado sube y cruza la altura `y`, -1 si baja, 0 si no la cruza. -/
def cruza (a b : Pt) (y : Int) : Int := (if a.y ≤ y then 1 else 0) - (if b.y ≤ y then 1 else 0)
/-- Positivo si `p` cae a un lado de la recta que pasa por `a` y `b`, negativo si al otro. -/
def giro (a b p : Pt) : Int := (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x)
/-- Lo que suma un lado: los cruces a la derecha del punto, con su signo. -/
def cuenta (a b p : Pt) : Int :=
  if cruza a b p.y = 1 ∧ 0 < giro a b p then 1 else if cruza a b p.y = -1 ∧ giro a b p < 0 then -1 else 0
/-- El camino que sale de `a` y pasa por los de la lista. -/
def camino (p : Pt) : Pt → List Pt → Int
  | _, [] => 0
  | a, b :: bs => cuenta a b p + camino p b bs
/-- Un contorno cerrado. -/
def vueltas (v : Pt) (vs : List Pt) (p : Pt) : Int := camino p v (vs ++ [v])

theorem horizontal_ok (a b p : Pt) (h : a.y = b.y) : cuenta a b p = 0 := by
  simp [cuenta, cruza, h]

/-- Una recta deja el lado `ab` a una parte y los puntos `p` y `q` a la otra. -/
def Separa (a b p q : Pt) : Prop :=
  ∃ A B C : Int, A * p.x + B * p.y ≤ C ∧ A * q.x + B * q.y ≤ C ∧ C < A * a.x + B * a.y ∧ C < A * b.x + B * b.y

theorem signo {A x : Int} (h : 0 < A * x) : 0 < x ↔ 0 < A := by
  constructor
  · intro hx; exact Int.pos_of_mul_pos_left h hx
  · intro hA; exact Int.pos_of_mul_pos_right h hA

/-- Un lado que cruza la altura de `v`: de qué parte queda `v` lo dice el signo de `A`. -/
theorem en_lado {A B C : Int} {a b v : Pt} (hv : A * v.x + B * v.y ≤ C) (ha : C < A * a.x + B * a.y) (hb : C < A * b.x + B * b.y)
    (h1 : a.y ≤ v.y) (h2 : v.y < b.y) : 0 < A * giro a b v := by
  have e : A * giro a b v = (b.y - v.y) * (A * a.x + B * a.y - C) + (v.y - a.y) * (A * b.x + B * b.y - C)
      + (b.y - a.y) * (C - (A * v.x + B * v.y)) := by unfold giro; grind
  have t1 : 0 < (b.y - v.y) * (A * a.x + B * a.y - C) := Int.mul_pos (by omega) (by omega)
  have t2 : 0 ≤ (v.y - a.y) * (A * b.x + B * b.y - C) := Int.mul_nonneg (by omega) (by omega)
  have t3 : 0 ≤ (b.y - a.y) * (C - (A * v.x + B * v.y)) := Int.mul_nonneg (by omega) (by omega)
  omega

/-- Un vértice entre las alturas de `p` y `q`: de qué parte de la cuerda queda lo dice el mismo signo. -/
theorem en_cuerda {A B C : Int} {p q v : Pt} (hp : A * p.x + B * p.y ≤ C) (hq : A * q.x + B * q.y ≤ C) (hv : C < A * v.x + B * v.y)
    (h1 : p.y < v.y) (h2 : v.y ≤ q.y) : 0 < A * -(giro p q v) := by
  have e : A * -(giro p q v) = (q.y - p.y) * (A * v.x + B * v.y - C) + (q.y - v.y) * (C - (A * p.x + B * p.y))
      + (v.y - p.y) * (C - (A * q.x + B * q.y)) := by unfold giro; grind
  have t1 : 0 < (q.y - p.y) * (A * v.x + B * v.y - C) := Int.mul_pos (by omega) (by omega)
  have t2 : 0 ≤ (q.y - v.y) * (C - (A * p.x + B * p.y)) := Int.mul_nonneg (by omega) (by omega)
  have t3 : 0 ≤ (v.y - p.y) * (C - (A * q.x + B * q.y)) := Int.mul_nonneg (by omega) (by omega)
  omega

/-- Los vértices a la derecha de la cuerda y entre las dos alturas: lo que cambia la cuenta de un lado al pasar de `p` a `q`. -/
def marca (p q v : Pt) : Int := if p.y < v.y ∧ v.y ≤ q.y ∧ 0 < -(giro p q v) then 1 else 0

theorem giro_vuelta (a b v : Pt) : giro b a v = -(giro a b v) := by unfold giro; grind

theorem cuenta_signo {A B C : Int} {a b v : Pt} (hv : A * v.x + B * v.y ≤ C) (ha : C < A * a.x + B * a.y) (hb : C < A * b.x + B * b.y) :
    cuenta a b v = if 0 < A then cruza a b v.y else 0 := by
  have g := giro_vuelta a b v
  have s1 : a.y ≤ v.y → v.y < b.y → (0 < giro a b v ↔ 0 < A) := fun x y => signo (en_lado hv ha hb x y)
  have s2 : b.y ≤ v.y → v.y < a.y → (0 < giro b a v ↔ 0 < A) := fun x y => signo (en_lado hv hb ha x y)
  rw [g] at s2
  by_cases h1 : a.y ≤ v.y <;> by_cases h2 : b.y ≤ v.y
  · simp [cuenta, cruza, h1, h2]
  · have := s1 h1 (by omega); simp [cuenta, cruza, h1, h2, this]
  · have := s2 h2 (by omega)
    have t : giro a b v < 0 ↔ 0 < A := by rw [← this]; omega
    simp [cuenta, cruza, h1, h2, t]
  · simp [cuenta, cruza, h1, h2]

theorem marca_signo {A B C : Int} {p q v : Pt} (hpq : p.y ≤ q.y) (hp : A * p.x + B * p.y ≤ C) (hq : A * q.x + B * q.y ≤ C)
    (hv : C < A * v.x + B * v.y) : marca p q v = if 0 < A then (if v.y ≤ q.y then 1 else 0) - (if v.y ≤ p.y then 1 else 0) else 0 := by
  by_cases h1 : v.y ≤ q.y <;> by_cases h2 : v.y ≤ p.y
  · have h3 : ¬ p.y < v.y := by omega
    simp [marca, h1, h2, h3]
  · have := signo (en_cuerda hp hq hv (by omega) h1)
    have h3 : p.y < v.y := by omega
    simp only [marca, h1, h2, h3, this, true_and, ite_true, ite_false]; split <;> rfl
  · omega
  · simp [marca, h1, h2]

theorem cambia {a b p q : Pt} (hpq : p.y ≤ q.y) (h : Separa a b p q) : cuenta a b q - cuenta a b p = marca p q a - marca p q b := by
  obtain ⟨A, B, C, hp, hq, ha, hb⟩ := h
  rw [cuenta_signo hp ha hb, cuenta_signo hq ha hb, marca_signo hpq hp hq ha, marca_signo hpq hp hq hb]
  unfold cruza; split <;> omega

/-- Todos los lados del camino cumplen `P`. -/
def Lados (P : Pt → Pt → Prop) : Pt → List Pt → Prop
  | _, [] => True
  | a, b :: bs => P a b ∧ Lados P b bs

theorem Lados.imp {P Q : Pt → Pt → Prop} (h : ∀ a b, P a b → Q a b) : ∀ (a : Pt) (l : List Pt), Lados P a l → Lados Q a l
  | _, [], _ => trivial
  | _, b :: bs, ⟨h1, h2⟩ => ⟨h _ _ h1, Lados.imp h b bs h2⟩

theorem camino_cambia {p q : Pt} (hpq : p.y ≤ q.y) (v : Pt) (vs : List Pt) (a : Pt) (h : Lados (Separa · · p q) a (vs ++ [v])) :
    camino q a (vs ++ [v]) - camino p a (vs ++ [v]) = marca p q a - marca p q v := by
  induction vs generalizing a with
  | nil => have := cambia hpq h.1; simp only [List.nil_append, camino]; omega
  | cons b bs ih =>
    have h1 := cambia hpq h.1
    have h2 := ih b h.2
    simp only [List.cons_append, camino]; omega

/-- **A cada lado lo separa una recta de los dos puntos ⇒ mismas vueltas.** -/
theorem misma_ok (v : Pt) (vs : List Pt) (p q : Pt) (h : Lados (Separa · · p q) v (vs ++ [v])) : vueltas v vs p = vueltas v vs q := by
  rcases Int.le_total p.y q.y with hy | hy
  · have := camino_cambia hy v vs v h; unfold vueltas; omega
  · have h' := Lados.imp (Q := (Separa · · q p)) (fun a b ⟨A, B, C, x, y, z, w⟩ => ⟨A, B, C, y, x, z, w⟩) v _ h
    have := camino_cambia hy v vs v h'; unfold vueltas; omega

/-- El lado `ab` está a más de `r` de `c`. Certificado: el vector `(A, B)` de `c` al punto más cercano, de largo `D` o menos. -/
def Aparte (c : Pt) (r : Int) (a b : Pt) : Prop :=
  ∃ A B D K : Int, 0 ≤ D ∧ A * A + B * B ≤ D * D ∧ D * r < K ∧ K ≤ A * (a.x - c.x) + B * (a.y - c.y) ∧ K ≤ A * (b.x - c.x) + B * (b.y - c.y)

/-- Los dos puntos caen en la misma parte de la recta del lado, sin tocarla. -/
def MismaParte (a b p q : Pt) : Prop := (0 < giro a b p ∧ 0 < giro a b q) ∨ (giro a b p < 0 ∧ giro a b q < 0)

theorem aparte_separa {c a b p q : Pt} {r : Int} (hr : 0 ≤ r) (h : Aparte c r a b) (hp : Disco.cerca c.x c.y r p.x p.y)
    (hq : Disco.cerca c.x c.y r q.x q.y) : Separa a b p q := by
  obtain ⟨A, B, D, K, hD, hAB, hK, ha, hb⟩ := h
  have k : ∀ v : Pt, Disco.cerca c.x c.y r v.x v.y → A * v.x + B * v.y ≤ A * c.x + B * c.y + D * r := by
    intro v hv
    have := Disco.producto_ok hD hr hAB hv
    have e : A * (v.x - c.x) + B * (v.y - c.y) = A * v.x + B * v.y - (A * c.x + B * c.y) := by grind
    omega
  have e : ∀ v : Pt, A * (v.x - c.x) + B * (v.y - c.y) = A * v.x + B * v.y - (A * c.x + B * c.y) := by intro v; grind
  rw [e] at ha hb
  exact ⟨A, B, A * c.x + B * c.y + D * r, k p hp, k q hq, by omega, by omega⟩

theorem parte_separa {a b p q : Pt} (h : MismaParte a b p q) : Separa a b p q := by
  have e : ∀ v : Pt, giro a b v = (b.x - a.x) * v.y - (b.y - a.y) * v.x - ((b.x - a.x) * a.y - (b.y - a.y) * a.x) := by
    intro v; unfold giro; grind
  have ea : giro a b a = 0 := by unfold giro; grind
  have eb : giro a b b = 0 := by unfold giro; grind
  rw [e] at ea eb
  rcases h with ⟨hp, hq⟩ | ⟨hp, hq⟩ <;> rw [e] at hp hq
  · refine ⟨b.y - a.y, -(b.x - a.x), -((b.x - a.x) * a.y - (b.y - a.y) * a.x) - 1, ?_, ?_, ?_, ?_⟩ <;> rw [Int.neg_mul] <;> omega
  · refine ⟨-(b.y - a.y), b.x - a.x, (b.x - a.x) * a.y - (b.y - a.y) * a.x - 1, ?_, ?_, ?_, ?_⟩ <;> rw [Int.neg_mul] <;> omega

/-- **Dentro de un disco, lo que está lejos no cuenta y lo que está cerca parte el disco en dos.** -/
theorem tesela_ok {c : Pt} {r : Int} (hr : 0 ≤ r) (v : Pt) (vs : List Pt) {p q : Pt}
    (hp : Disco.cerca c.x c.y r p.x p.y) (hq : Disco.cerca c.x c.y r q.x q.y)
    (h : Lados (fun a b => Aparte c r a b ∨ MismaParte a b p q) v (vs ++ [v])) : vueltas v vs p = vueltas v vs q :=
  misma_ok v vs p q (Lados.imp (fun _ _ h => h.elim (fun h => aparte_separa hr h hp hq) parte_separa) v _ h)

/-- El caso de ningún lado cerca: con mirar el centro basta. También es el del disco inscrito que usan los grupos. -/
theorem entera_ok {c : Pt} {r : Int} (hr : 0 ≤ r) (v : Pt) (vs : List Pt) {p : Pt} (hp : Disco.cerca c.x c.y r p.x p.y)
    (h : Lados (Aparte c r) v (vs ++ [v])) : vueltas v vs p = vueltas v vs c :=
  tesela_ok hr v vs hp (by unfold Disco.cerca; simp; exact Disco.cuadrado_nonneg r) (Lados.imp (fun _ _ h => .inl h) v _ h)

theorem camino_cero {p : Pt} (l : List Pt) (a : Pt) (h : (∀ v ∈ a :: l, p.y < v.y) ∨ (∀ v ∈ a :: l, v.y ≤ p.y)) : camino p a l = 0 := by
  induction l generalizing a with
  | nil => rfl
  | cons b bs ih =>
    have h2 : camino p b bs = 0 := ih b (h.imp (fun h v hv => h v (List.mem_cons_of_mem _ hv)) (fun h v hv => h v (List.mem_cons_of_mem _ hv)))
    have h1 : cruza a b p.y = 0 := by
      unfold cruza
      rcases h with h | h
      · have x := h a (by simp); have y := h b (by simp); rw [ite_eq_right (by omega), ite_eq_right (by omega)]; rfl
      · have x := h a (by simp); have y := h b (by simp); rw [ite_eq_left x, ite_eq_left y]; rfl
    simp [camino, h2, cuenta, h1]

theorem cota (l : List Pt) (y : Int) : (∃ m, m ≤ y ∧ ∀ v ∈ l, m < v.y) ∧ (∃ m, y ≤ m ∧ ∀ v ∈ l, v.y ≤ m) := by
  induction l with
  | nil => exact ⟨⟨y, Int.le_refl _, by simp⟩, ⟨y, Int.le_refl _, by simp⟩⟩
  | cons a as ih =>
    obtain ⟨⟨m, h1, h2⟩, ⟨n, h3, h4⟩⟩ := ih
    refine ⟨⟨min m (a.y - 1), by omega, ?_⟩, ⟨max n a.y, by omega, ?_⟩⟩
    · intro v hv; rcases List.mem_cons.mp hv with rfl | hv
      · omega
      · have := h2 v hv; omega
    · intro v hv; rcases List.mem_cons.mp hv with rfl | hv
      · omega
      · have := h4 v hv; omega

theorem lados_de {P : Pt → Prop} : ∀ (a : Pt) (l : List Pt), (∀ v ∈ a :: l, P v) → Lados (fun a b => P a ∧ P b) a l
  | _, [], _ => trivial
  | a, b :: bs, h => ⟨⟨h a (by simp), h b (by simp)⟩, lados_de b bs fun v hv => h v (List.mem_cons_of_mem _ hv)⟩

/-- **Una recta deja a `p` en una parte y todos los vértices en la otra ⇒ `p` está fuera.** -/
theorem lejos_ok (v : Pt) (vs : List Pt) (p : Pt) (A B C : Int) (hp : A * p.x + B * p.y ≤ C) (h : ∀ w ∈ v :: vs, C < A * w.x + B * w.y) :
    vueltas v vs p = 0 := by
  have h' : ∀ w ∈ v :: (vs ++ [v]), C < A * w.x + B * w.y := by
    intro w hw; apply h; simp at hw ⊢; rcases hw with hw | hw | hw <;> simp [hw]
  have sep : ∀ q : Pt, A * q.x + B * q.y ≤ C → vueltas v vs p = vueltas v vs q := fun q hq =>
    misma_ok v vs p q (Lados.imp (fun _ _ h => ⟨A, B, C, hp, hq, h.1, h.2⟩) v _ (lados_de v _ h'))
  obtain ⟨⟨m, h1, h2⟩, ⟨n, h3, h4⟩⟩ := cota (v :: (vs ++ [v])) p.y
  rcases Int.le_total 0 B with hB | hB
  · rw [sep ⟨p.x, m⟩ (by have := Int.mul_le_mul_of_nonneg_left h1 hB; simp only; omega)]
    exact camino_cero _ _ (.inl h2)
  · rw [sep ⟨p.x, n⟩ (by have := Int.mul_le_mul_of_nonpos_left hB h3; simp only; omega)]
    exact camino_cero _ _ (.inr h4)

end Vueltas

#print axioms Vueltas.horizontal_ok
#print axioms Vueltas.misma_ok
#print axioms Vueltas.tesela_ok
#print axioms Vueltas.entera_ok
#print axioms Vueltas.lejos_ok
