#pragma once
#include <QString>
#include <QMap>

// Small translation helper: French is the reference, EN/ES in dictionary.
struct MdsTranslation { const char *en; const char *es; };

inline const QMap<QString, MdsTranslation> &mdsDictionary()
{
    static const QMap<QString, MdsTranslation> dict = {
        { "Contenu du fichier DSK (Ko utilisés/libres : %1/%2)",
          { "DSK file content (KB used/free: %1/%2)", "Contenido del fichero DSK (Ko usados/libres: %1/%2)" } },
        { "Nom Fichier", { "File name", "Nombre Fichero" } },
        { "User", { "User", "Usuario" } },
        { "Lecture seule", { "Read-only", "Sólo lectura" } },
        { "Caché", { "Hidden", "Oculto" } },
        { "Type", { "Type", "Tipo" } },
        { "Taille", { "Size", "Tamaño" } },
        { "Ajouter fichier(s)", { "Add file(s)", "Añadir fichero(s)" } },
        { "Exporter fichier(s)", { "Export file(s)", "Exportar fichero(s)" } },
        { "Renommer fichier(s)", { "Rename file(s)", "Renombrar fichero(s)" } },
        { "Supprimer fichier(s)", { "Delete file(s)", "Borrar fichero(s)" } },
        { "Import :", { "Import:", "Importar:" } },
        { "Forcer BINAIRE", { "Force BINARY", "Forzar BINARIO" } },
        { "Forcer ASCII", { "Force ASCII", "Forzar ASCII" } },
        { "Choix utilisateur", { "User choice", "Elección usuario" } },
        { "Voir secteurs", { "View sectors", "Ver sectores" } },
        { "Export :", { "Export:", "Exportar:" } },
        { "Avec en-tête", { "With header", "Con cabecera" } },
        { "Sans en-tête", { "Without header", "Sin cabecera" } },
        { "Voir Directory", { "View Directory", "Ver Directory" } },
        { "Voir fichier", { "View file", "Ver fichero" } },
        { "Créer DSK", { "Create DSK", "Crear DSK" } },
        { "Lire DSK", { "Read DSK", "Leer DSK" } },
        { "Sauver DSK", { "Save DSK", "Guardar DSK" } },
        { "Sauver sous", { "Save as", "Guardar como" } },
        { "Ecriture vers A:", { "Write to A:", "Escritura a A:" } },
        { "Lecture depuis A:", { "Read from A:", "Lectura de A:" } },
        { "Formatter", { "Format", "Formatear" } },
        { "Permettre plus de 42 pistes", { "Allow more than 42 tracks", "Permitir más de 42 pistas" } },
        { "Utiliser deux fenêtres", { "Use two windows", "Usar dos ventanas" } },
        { "Nettoyage automatique des en-têtes au format AMSDOS",
          { "Automatic cleaning of AMSDOS headers", "Limpieza automática de cabeceras AMSDOS" } },
        { "Copier =>", { "Copy =>", "Copiar =>" } },
        { "Copier <=", { "Copy <=", "Copiar <=" } },
        { "Echanger", { "Swap", "Intercambiar" } },
        { "Comparer", { "Compare", "Comparar" } },
    };
    return dict;
}

inline QString mdsTr(int lang, const QString &fr)
{
    if (lang == 0) return fr;
    auto it = mdsDictionary().find(fr);
    if (it == mdsDictionary().end()) return fr;
    return QString::fromUtf8(lang == 1 ? it->en : it->es);
}
