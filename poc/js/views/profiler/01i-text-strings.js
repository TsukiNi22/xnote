/* xnote POC - Profiler strings of the text tool. */
(function () {
    "use strict";

    window.XN.i18n.register({
        en: {
            "pr.nav.text": "Text tool", "pr.tx.lead": "Correct a text, or rewrite it in the way a person speaks. A small rule engine, nothing is sent.",
            "pr.tx.person": "Way of speaking of", "pr.tx.set": "Rule set", "pr.tx.mode": "Mode", "pr.tx.mode.correct": "Correct only", "pr.tx.mode.style": "Rewrite in style", "pr.tx.mode.both": "Both",
            "pr.tx.voice": "{tone}, formality {formality}/5, {sentence} sentences.", "pr.tx.edit_voice": "Edit their way of speaking",
            "pr.tx.input": "Your text", "pr.tx.placeholder": "Paste a text here", "pr.tx.local": "Processed here, never sent.", "pr.tx.undo": "Undo accept",
            "pr.tx.result": "Result", "pr.tx.accept": "Accept", "pr.tx.copied": "Result copied", "pr.tx.accepted": "Result accepted into your text", "pr.tx.unchanged": "No rule changed the text.", "pr.tx.empty": "Paste a text to see the result.",
            "pr.tx.rules": "Rules", "pr.tx.rules_unused": "This mode only uses the way of speaking.", "pr.tx.add_rule": "Add a rule…", "pr.tx.reset": "Reset the sets", "pr.tx.test": "Test", "pr.tx.sample": "Sample text",
            "pr.tx.changes.one": "{n} change", "pr.tx.changes.other": "{n} changes", "pr.tx.nothing": "(nothing)",
            "pr.tx.from": "Replace", "pr.tx.to": "With", "pr.tx.pattern": "Regular expression", "pr.tx.groups": "$1, $2… reuse the groups", "pr.tx.bad_pattern": "Invalid regular expression", "pr.tx.words": "Words per sentence", "pr.tx.max_words": "{n} words at most",
            "pr.tx.type.spelling": "Spelling", "pr.tx.type.punctuation": "Punctuation", "pr.tx.type.word": "Word", "pr.tx.type.regex": "Regex", "pr.tx.type.tone": "Tone", "pr.tx.type.length": "Sentence length",
            "pr.tx.type.greeting": "Greeting", "pr.tx.type.signature": "Signature", "pr.tx.type.emoji": "Emoji", "pr.tx.type.expression": "Expression", "pr.tx.type.vocabulary": "Vocabulary",
            "pr.tx.hint.spelling": "Common misspellings", "pr.tx.hint.punctuation": "Spaces, capitals, repeated marks",
            "pr.tx.why_set": "Rule set \"{name}\": {why}", "pr.tx.why_style": "{name}'s way of speaking: {why}",
            "pr.tx.why.spelling": "misspelled word", "pr.tx.why.punctuation": "punctuation or capital", "pr.tx.why.word": "word replacement", "pr.tx.why.regex": "pattern replacement", "pr.tx.why.tone": "level of formality",
            "pr.tx.why.length": "sentence too long", "pr.tx.why.greeting": "usual greeting", "pr.tx.why.signature": "usual signature", "pr.tx.why.emoji": "emoji habit", "pr.tx.why.expression": "usual expression", "pr.tx.why.vocabulary": "preferred word",
        },
        fr: {
            "pr.nav.text": "Outil texte", "pr.tx.lead": "Corrigez un texte, ou réécrivez-le à la façon d'une personne. Un petit moteur de règles, rien n'est envoyé.",
            "pr.tx.person": "Façon de parler de", "pr.tx.set": "Jeu de règles", "pr.tx.mode": "Mode", "pr.tx.mode.correct": "Corriger seulement", "pr.tx.mode.style": "Réécrire dans le style", "pr.tx.mode.both": "Les deux",
            "pr.tx.voice": "{tone}, formalité {formality}/5, phrases {sentence}.", "pr.tx.edit_voice": "Modifier sa façon de parler",
            "pr.tx.input": "Votre texte", "pr.tx.placeholder": "Collez un texte ici", "pr.tx.local": "Traité ici, jamais envoyé.", "pr.tx.undo": "Annuler l'acceptation",
            "pr.tx.result": "Résultat", "pr.tx.accept": "Accepter", "pr.tx.copied": "Résultat copié", "pr.tx.accepted": "Résultat repris dans votre texte", "pr.tx.unchanged": "Aucune règle n'a changé le texte.", "pr.tx.empty": "Collez un texte pour voir le résultat.",
            "pr.tx.rules": "Règles", "pr.tx.rules_unused": "Ce mode n'utilise que la façon de parler.", "pr.tx.add_rule": "Ajouter une règle…", "pr.tx.reset": "Réinitialiser les jeux", "pr.tx.test": "Tester", "pr.tx.sample": "Texte d'essai",
            "pr.tx.changes.one": "{n} changement", "pr.tx.changes.other": "{n} changements", "pr.tx.nothing": "(rien)",
            "pr.tx.from": "Remplacer", "pr.tx.to": "Par", "pr.tx.pattern": "Expression régulière", "pr.tx.groups": "$1, $2… reprennent les groupes", "pr.tx.bad_pattern": "Expression régulière invalide", "pr.tx.words": "Mots par phrase", "pr.tx.max_words": "{n} mots au plus",
            "pr.tx.type.spelling": "Orthographe", "pr.tx.type.punctuation": "Ponctuation", "pr.tx.type.word": "Mot", "pr.tx.type.regex": "Regex", "pr.tx.type.tone": "Ton", "pr.tx.type.length": "Longueur des phrases",
            "pr.tx.type.greeting": "Salutation", "pr.tx.type.signature": "Signature", "pr.tx.type.emoji": "Emoji", "pr.tx.type.expression": "Expression", "pr.tx.type.vocabulary": "Vocabulaire",
            "pr.tx.hint.spelling": "Fautes courantes", "pr.tx.hint.punctuation": "Espaces, majuscules, signes répétés",
            "pr.tx.why_set": "Jeu \"{name}\" : {why}", "pr.tx.why_style": "Façon de parler de {name} : {why}",
            "pr.tx.why.spelling": "mot mal écrit", "pr.tx.why.punctuation": "ponctuation ou majuscule", "pr.tx.why.word": "remplacement de mot", "pr.tx.why.regex": "remplacement par motif", "pr.tx.why.tone": "niveau de formalité",
            "pr.tx.why.length": "phrase trop longue", "pr.tx.why.greeting": "salutation habituelle", "pr.tx.why.signature": "signature habituelle", "pr.tx.why.emoji": "habitude d'emoji", "pr.tx.why.expression": "expression habituelle", "pr.tx.why.vocabulary": "mot préféré",
        },
    });
})();
