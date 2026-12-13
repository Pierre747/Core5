#!/usr/bin/env fish
# CORE5 — signe une version avant de la flasher ou de la publier (0.9.20).
#
#   fish signer.fish                      # clé : ~/core5-cle/core5_signing_key.pem
#   fish signer.fish /chemin/vers/cle.pem
#
# Ce que fait le script, dans le dossier du paquet :
#   1. vérifie les fichiers livrés (SHA256SUMS) ;
#   2. signe core5_tab5-unsigned.bin avec ta clé privée -> core5_tab5.bin ;
#   3. revérifie la signature avec la clé publique tirée de la même clé ;
#   4. refait l'image complète (-complet.bin) avec le programme signé ;
#   5. écrit SHA256SUMS.signe (programme signé + image complète) ;
#   6. prépare la Release : dossier core5-tab5-<version>/ et son zip, avec
#      les seuls fichiers signés (ni ce script, ni le programme non signé).
# La clé privée n'est jamais copiée : elle reste où elle est.
# Le programme flashé par USB doit être signé : la Tab5 n'accepte ensuite
# que les mises à jour signées par la même clé.

# "version" est réservé par fish (sa propre version, en lecture seule).
set core5_version @VERSION@
set paquet core5-tab5-beta-$core5_version
set cle ~/core5-cle/core5_signing_key.pem
if test (count $argv) -ge 1
    set cle $argv[1]
end

function stop
    set_color red
    echo "✗ $argv"
    set_color normal
    exit 1
end

function ok
    set_color green
    echo "✓ $argv"
    set_color normal
end

set ici (path resolve (dirname (status filename)))
cd $ici; or stop "dossier du paquet introuvable"

command -q espsecure; or stop "espsecure absent : pipx install esptool (ou pip install --user esptool)"
command -q esptool; or stop "esptool absent : pipx install esptool"
test -f $cle; or stop "clé introuvable : $cle (voir LISEZMOI, étape « Créer ta clé »)"
set cle (path resolve $cle)
string match -q "$ici/*" $cle; and stop "la clé est dans le dossier du paquet : range-la dans ~/core5-cle, hors de tout dépôt"
test -f core5_tab5-unsigned.bin; or stop "core5_tab5-unsigned.bin absent : lance le script depuis le dossier $paquet"

sha256sum --quiet -c SHA256SUMS; or stop "fichiers du paquet abîmés : retélécharge le zip"
ok "fichiers du paquet vérifiés"

espsecure sign-data --version 2 --keyfile $cle --output core5_tab5.bin core5_tab5-unsigned.bin
or stop "signature impossible (clé RSA-3072 ? mot de passe ?)"
ok "core5_tab5.bin signé"

set pub (mktemp --suffix=.pem)
espsecure extract-public-key --version 2 --keyfile $cle $pub >/dev/null
or begin; rm -f $pub; stop "clé publique impossible à extraire"; end
espsecure verify-signature --version 2 --keyfile $pub core5_tab5.bin >/dev/null
set verifie $status
rm -f $pub
test $verifie -eq 0; or stop "la signature ne se vérifie pas : ne flashe pas ce fichier"
ok "signature vérifiée avec ta clé publique"

echo "Empreinte de ta clé (doit rester la même d'une version à l'autre) :"
espsecure signature-info-v2 core5_tab5.bin 2>/dev/null | string match -r 'Public key digest.*' | string replace -r '.*: ' '  '

rm -f $paquet-complet.bin
esptool --chip esp32p4 merge-bin -o $paquet-complet.bin @flash_args >/dev/null
or stop "image complète impossible à refaire"
ok "$paquet-complet.bin refaite avec le programme signé"

sha256sum core5_tab5.bin $paquet-complet.bin > SHA256SUMS.signe
ok "SHA256SUMS.signe écrit"

# Ce que reçoivent les utilisateurs : le paquet sans rien de non signé.
set release core5-tab5-$core5_version
rm -rf $release $release.zip
mkdir -p $release/bootloader $release/partition_table $release/lang
cp bootloader/bootloader.bin $release/bootloader/
cp partition_table/partition-table.bin $release/partition_table/
cp ota_data_initial.bin core5_tab5.bin flash_args core5_log.py $release/
cp lang/*.lang $release/lang/
cp $paquet-complet.bin $release/$release-complet.bin
cd $release
sha256sum $release-complet.bin core5_tab5.bin ota_data_initial.bin bootloader/bootloader.bin \
    partition_table/partition-table.bin flash_args core5_log.py lang/*.lang > SHA256SUMS
cd ..
python3 -m zipfile -c $release.zip $release/ >/dev/null
or stop "zip de la Release impossible"
ok "Release prête : $release.zip (et le dossier $release/)"
echo
echo "Prêt. Flash par USB :"
echo "  esptool --chip esp32p4 -p /dev/ttyACM0 -b 460800 write-flash @flash_args"
echo "Fichiers de la Release GitHub : core5_tab5.bin (ce nom exact, c'est lui que"
echo "la Tab5 télécharge), $release-complet.bin et $release.zip."
