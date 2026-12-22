# Firmar los commits

1. Crea la clave: `gpg --full-generate-key`.
2. Busca su identificador, `gpg --list-secret-keys --keyid-format=long`, y díselo a Git:
   ```sh
   git config --global user.signingkey IDENTIFICADOR
   git config --global commit.gpgsign true
   ```
3. Exporta la parte pública, `gpg --armor --export IDENTIFICADOR`, y pégala en <https://github.com/settings/keys>.
4. Para comprobar firmas: `git log --show-signature`.
5. En GitHub se puede exigir la firma en `main`: Settings → Rules → Require signed commits.
