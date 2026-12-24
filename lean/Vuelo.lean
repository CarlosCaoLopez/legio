/-
  Convertir en dibujo las órdenes según se leen, sin saber con qué estado se llega a ellas.

  Un trozo del contenido se lee antes de saber qué hubo delante. Quien lo lee supone una matriz y un estado de texto, y
  cambia una racha de órdenes por lo que dibujan; el color y la fuente que no ha visto poner quedan pendientes. Más tarde se
  ejecuta lo encogido, y entonces se comprueba que lo supuesto era verdad.

  1. `cuece_ok`   Si la matriz y el estado de texto son los supuestos, ejecutar la racha encogida dibuja lo mismo, en el
                  mismo orden, y deja el mismo estado que ejecutar las órdenes una a una.
  2. `cambia_ok`  Y por eso se puede cambiar dentro de un contenido más largo.
  3. `grosor_ok`  La tinta de un trazo finísimo es su grosor por el largo: se puede sumar el largo antes de saber el grosor.
  4. `cabe_c`     Con los topes del C, el largo sumado en un píxel cabe en 63 bits (con Tinta.cabe_ok).

  El C comprueba la matriz y el estado de texto al ejecutar cada racha, y si no son los supuestos repite la página sin la
  ruta. No está demostrado que la cobertura de 2x2 píxeles sea el área del polígono, ni el error de poner la tinta de un trazo
  en los píxeles de su eje: eso lo miran las pruebas. Lean 4.35.0, sin Mathlib.
-/
namespace Vuelo

/-- El estado que importa: matriz, estado de texto, color de relleno y fuente. -/
structure Estado (M T K F : Type) where
  m : M
  t : T
  color : K
  fuente : F

/-- Las órdenes que se encogen: poner color, poner fuente, un relleno diminuto `p` y una cadena diminuta `s`. -/
inductive Op (K F P S : Type) where
  | color (k : K)
  | fuente (f : F)
  | mota (p : P)
  | letras (s : S)

variable {M T K F P S C : Type}

/-- Ejecutar una a una: lo que se dibuja (cobertura y color, en orden) y el estado que queda. -/
def corre (cob : M → P → C) (tex : M → T → F → S → C) : Estado M T K F → List (Op K F P S) → List (C × K) × Estado M T K F
  | e, [] => ([], e)
  | e, .color k :: l => corre cob tex { e with color := k } l
  | e, .fuente f :: l => corre cob tex { e with fuente := f } l
  | e, .mota p :: l => let r := corre cob tex e l; ((cob e.m p, e.color) :: r.1, r.2)
  | e, .letras s :: l => let r := corre cob tex e l; ((tex e.m e.t e.fuente s, e.color) :: r.1, r.2)

/-- Lo encogido: las coberturas, cada una con su color o pendiente, y el color y la fuente del final si se pusieron. -/
structure Racha (K F C : Type) where
  motas : List (C × Option K)
  color : Option K
  fuente : Option F

/-- Encoger con la matriz `m` y el estado de texto `t` supuestos. `k`, `f`: el color y la fuente vistos hasta ahora. Una
cadena sin fuente vista no se puede encoger. -/
def cuece (cob : M → P → C) (tex : M → T → F → S → C) (m : M) (t : T) : Option K → Option F → List (Op K F P S) → Option (Racha K F C)
  | k, f, [] => some ⟨[], k, f⟩
  | _, f, .color k :: l => cuece cob tex m t (some k) f l
  | k, _, .fuente f :: l => cuece cob tex m t k (some f) l
  | k, f, .mota p :: l => (cuece cob tex m t k f l).map fun r => { r with motas := (cob m p, k) :: r.motas }
  | _, none, .letras _ :: _ => none
  | k, some f, .letras s :: l => (cuece cob tex m t k (some f) l).map fun r => { r with motas := (tex m t f s, k) :: r.motas }

/-- Ejecutar lo encogido: lo pendiente toma el color del estado con que se llega. -/
def pon (e : Estado M T K F) (r : Racha K F C) : List (C × K) × Estado M T K F :=
  (r.motas.map fun q => (q.1, q.2.getD e.color), { e with color := r.color.getD e.color, fuente := r.fuente.getD e.fuente })

theorem cuece_gen (cob : M → P → C) (tex : M → T → F → S → C) (e : Estado M T K F) (l : List (Op K F P S)) :
    ∀ (k : Option K) (f : Option F) (r : Racha K F C), cuece cob tex e.m e.t k f l = some r →
      pon e r = corre cob tex { e with color := k.getD e.color, fuente := f.getD e.fuente } l := by
  induction l with
  | nil => intro k f r h; simp only [cuece, Option.some.injEq] at h; subst h; rfl
  | cons o l ih =>
    intro k f r h
    cases o with
    | color c => simp only [cuece] at h; exact ih (some c) f r h
    | fuente c => simp only [cuece] at h; exact ih k (some c) r h
    | mota p =>
      simp only [cuece, Option.map_eq_some_iff] at h
      obtain ⟨r', h', rfl⟩ := h
      have := ih k f r' h'
      simp only [corre, ← this, pon, List.map_cons]
    | letras s =>
      cases f with
      | none => simp [cuece] at h
      | some f =>
        simp only [cuece, Option.map_eq_some_iff] at h
        obtain ⟨r', h', rfl⟩ := h
        have := ih k (some f) r' h'
        simp only [Option.getD_some] at this
        simp only [corre, ← this, pon, List.map_cons, Option.getD_some]

/-- **Encoger no cambia nada** si se llega con la matriz y el estado de texto supuestos. -/
theorem cuece_ok (cob : M → P → C) (tex : M → T → F → S → C) (m : M) (t : T) (e : Estado M T K F) (l : List (Op K F P S)) (r : Racha K F C)
    (hm : e.m = m) (ht : e.t = t) (h : cuece cob tex m t none none l = some r) : pon e r = corre cob tex e l := by
  subst hm; subst ht; exact cuece_gen cob tex e l none none r h

theorem corre_mas (cob : M → P → C) (tex : M → T → F → S → C) (a b : List (Op K F P S)) (e : Estado M T K F) :
    corre cob tex e (a ++ b) = ((corre cob tex e a).1 ++ (corre cob tex (corre cob tex e a).2 b).1, (corre cob tex (corre cob tex e a).2 b).2) := by
  induction a generalizing e with
  | nil => rfl
  | cons o a ih => cases o <;> simp only [List.cons_append, corre, ih]

/-- **En medio de un contenido**: ejecutar lo encogido y luego lo que sigue es ejecutarlo todo. -/
theorem cambia_ok (cob : M → P → C) (tex : M → T → F → S → C) (m : M) (t : T) (e : Estado M T K F) (l resto : List (Op K F P S)) (r : Racha K F C)
    (hm : e.m = m) (ht : e.t = t) (h : cuece cob tex m t none none l = some r) :
    ((pon e r).1 ++ (corre cob tex (pon e r).2 resto).1, (corre cob tex (pon e r).2 resto).2) = corre cob tex e (l ++ resto) := by
  rw [cuece_ok cob tex m t e l r hm ht h, corre_mas]

/-- **El grosor, al final**: sumar largos y multiplicar una vez es sumar las tintas. -/
theorem grosor_ok {Q : Type} (w : Int) (largo : Q → Int) (l : List Q) :
    l.foldr (fun q s => w * largo q + s) 0 = w * l.foldr (fun q s => largo q + s) 0 := by
  induction l with
  | nil => simp
  | cons q l ih => rw [List.foldr_cons, ih, List.foldr_cons, Int.mul_add]

/-- 2^31 lados de hasta 8 unidades de 2^28 caben, con el doble de sitio para el redondeo. -/
theorem cabe_c : (2 ^ 31 : Int) * (8 * 2 ^ 28 + 2 ^ 20) < 2 ^ 63 := by decide

end Vuelo
#print axioms Vuelo.cuece_ok
#print axioms Vuelo.cambia_ok
#print axioms Vuelo.grosor_ok
#print axioms Vuelo.cabe_c
