# Entropia dinamica — specifica e piano di integrazione XMB

Punto di partenza: `63719be`. Questo documento conserva il progetto completo, comprese le intenzioni visive da collaudare. Non è un elenco di funzionalità già verificate. La configurazione Classic deve conservare l'aspetto e le interazioni della versione precedente.

## Ricostruzione geometrica

Durante il ciclo ogni filamento possiede una fascia della griglia. Finché è libero, le righe della sua fascia sono raccolte intorno alla traiettoria del filo. Al diminuire dell’entropia locale si distendono lungo la superficie curva, fino a condividere i bordi con le fasce adiacenti. Per lo stesso flusso non si disegna un secondo piano sottostante. A riposo si torna alla griglia indicizzata. La variante a glifi conserva il proprio percorso separato.

## Esperienza

Il mega flusso non chiude l'animazione: apre una finestra di gioco. La deformazione attraversa il desktop virtuale, non esplode contemporaneamente su ogni schermo. Davanti alla cresta il piano è ancora continuo; dietro la cresta perde coesione, si sfila longitudinalmente in fili e si apre anche in profondità. Alcuni passano davanti all'osservatore, altri arretrano. Il colore del flusso, la fase e il moto di fondo sopravvivono. Il cursore può tenere disordinata un'area mentre le altre si ricostruiscono. Nessuna dissolvenza usata come sostituto della separazione geometrica.

### Prima della distruzione: condizioni da preservare

- Le particelle trascinate conservano lo spostamento e riprendono la deriva senza richiamo elastico. Gli attraversamenti del flusso producono due fronti; un avvicinamento senza attraversamento non è un urto. Il trasferimento tra nastri tiene conto della profondità.
- L'onda si attenua lungo la traiettoria senza la vecchia scadenza a distanza fissa. I bordi ordinari sono aperti. In modalità Pac-Man il fronte rientra dal lato opposto con energia residua; il bordo è quello del dominio, non il bordo di ciascun monitor. Più intensità iniziale e propagazione più lunga rispetto al comportamento normale.
- Due creste contrapposte sullo stesso flusso generano una nuova onda bilaterale più veloce. La reazione a catena è opzionale: i fronti secondari possono collidere ma perdono forza, scaldano meno e non alimentano da soli una successione infinita di eventi. I nuovi urti delle particelle apportano energia. Mantenere i limiti di lavoro e il disaccoppiamento dalla densità delle scie.
- Accumulo → instabilità diffusa → supercriticità → convergenza al punto caldo → mega onda → assorbimento delle scie d'urto e calma. Non programmare esplosioni periodiche. Conservare sensibilità, soglia, intensità e tempo di riequilibrio. Il test manuale è l'unica scorciatoia esplicita. Evitare lampi a pieno schermo.
- Il passaggio trascina particelle e nebulose. La calma della superficie e la ricostruzione delle stringhe hanno tempi diversi: non troncare la fase interattiva al termine della calma.

## Stato delle stringhe e metrica del disordine

Un unico modello per tutte le modalità. La longitudine è il parametro comune lungo il flusso; ciascuna stringa ha quota e profondità proprie rispetto al piano, inerzia, velocità, tensione e coesione. Frequenza, fase, energia, affinità, appartenenza originale e aggregazione possono derivare da indici stabili e vicinato invece di richiedere oggetti separati. La geometria si aggiorna a passo fisso; il rendering non deve modificare il mondo.

| Entropia indicativa | Aspetto voluto |
| --- | --- |
| 100% | Separazione completa, massima dispersione |
| 80% | Stringhe libere, moti individuali instabili |
| 60% | Intrecci e aggregazioni spontanee |
| 40% | Fasci organizzati, zone ancora aperte |
| 20% | Cucitura avanzata, ultimi residui luminosi |
| 0% | Piano normale, nessuna geometria separata visibile |

Le percentuali sono riferimenti artistici, non scatti obbligatori. La durata dipende dal moto e dal contatto, non soltanto da un conto alla rovescia. Tre scale: **globale** per l'intero desktop, **di flusso** per ogni nastro, **locale** per ogni segmento. Propagazione dissipativa tra vicini: un tratto instabile può riaprire un tratto ordinato. L'interazione può prolungare il gioco, la persistenza può sospendere il ritorno automatico. Il comando di ricomposizione deve poter prevalere anche sul blocco.

## Interazione

| Gesto o condizione | Risposta desiderata |
| --- | --- |
| Movimento lento | Trascinamento e attrazione morbida |
| Movimento rapido | Turbolenza e dispersione, come una mano in una tenda di fili |
| Rotazione | Vortice che sopravvive per inerzia all'allontanamento |
| Passaggi alternati | Oscillazioni e onde di tensione che viaggiano lungo le stringhe |
| Puntatore fermo | Organizzazione graduale intorno al campo, non accumulo illimitato |
| Passaggio in un fascio | Separazione e intreccio, anche con flussi diversi se consentito |
| Piano già ricomposto | Sfilacciamento locale senza esplosione solo con l'opzione manuale |

Convertire il puntatore in coordinate globali tenendo conto di zoom, traslazione, specchio e monitor. Non intercettare clic, icone, finestre o menu. Le particelle continuano a interagire con le stringhe liberate. Lo scambio di energia non deve produrre una retroazione senza limiti.

## Ricostruzione: soluzioni da conservare tutte

La gerarchia visiva è **fili → coppie → piccoli fasci → cordoni → nastri indipendenti → piano parziale → superficie continua**. Possibili doppie eliche temporanee. L'aggregazione deve poter essere interrotta finché il gioco è attivo.

1. **Magnetica**: le stringhe vicine si raccolgono in fasci e si riallineano con inerzia, senza rimbalzo collettivo alla posizione iniziale.
2. **Cerniera**: un fronte luminoso cuce il piano nella sua lunghezza. Davanti resta il caos, dietro ritorna la superficie. Il cursore può riaprire tratti locali.
3. **Gravitazionale**: nuclei mobili attraggono stringhe, si fondono e si distendono. Effetto orbitale sulle particelle vicine come obiettivo visivo.
4. **Risonanza**: frequenze, ampiezze e fasi indipendenti si sincronizzano prima tra vicini e poi tra gruppi.
5. **Onda inversa**: due fronti di ricostruzione rientrano dai limiti del desktop verso il centro, con una pulsazione leggera alla congiunzione.
6. **Evolutiva**: scambi di posizione e affinità tra fasci compatibili; variare il riordino interno senza riscrivere numero, colori o impostazioni dei flussi.
7. **Ibrida**: risonanza → attrazione magnetica → ricucitura → quiete → ritorno al moto di fondo.
8. **Casuale**: scegliere una modalità alla nascita di un evento, non a ogni fotogramma. Scelta coerente tra monitor.
9. **Adattiva**: privilegiare gravitazione per grande dispersione, magnetismo per vicini disordinati, risonanza per fili fuori fase, cerniera per piani parziali, onda inversa per distruzioni estese ed evoluzione per intrecci. Possibilità di soluzioni diverse per regione; evitare commutazioni brusche.
10. **Personalizzata**: mixer delle forze. Pesi iniziali: magnetismo 70%, gravità 30%, risonanza 80%, cerniera 50%, onda inversa 20%, evoluzione 40%, coesione 70%, repulsione 20%. Sono contributi indipendenti; mantenere il sistema limitato anche con tutti i pesi al massimo.

## Fenomeni emergenti

Renderli opzionali, rari e dipendenti dallo stato. Non usare un timer casuale come causa fisica.

- Nodi energetici negli intrecci che trattengono e poi cedono energia.
- Vortici persistenti mantenuti dall'inerzia.
- Rotture secondarie per eccesso di tensione nei fasci.
- Fusioni temporanee tra flussi vicini, poi separazione.
- Risonanza armonica tra gruppi o flussi coerenti.
- Residui luminosi e frammenti dopo la ricostruzione.
- Collasso locale senza supercriticità dell'intero desktop.

## Pannello, profili e comandi

- **Generale**: abilitazione esplicita, tre scale dell'entropia, propagazione e intreccio. Richiede flussi e particelle volumetriche 3D.
- **Distruzione**: 8–128 stringhe per flusso, dispersione verticale e in profondità, tensione, persistenza del caos 1–120 s e distruzione persistente.
- **Interazione**: abilitazione, attrazione, repulsione, turbolenza, vortici, inerzia e sfilacciamento manuale.
- **Ricomposizione**: metodo, velocità, dissipazione, soglia di aggregazione e otto pesi. I moltiplicatori dinamici vanno da 0,1× a 3×, soglie e pesi da 0 a 100%.
- **Fenomeni**: un interruttore per ciascuno dei sette effetti.
- **Diagnostica**: entropia, energia, stringhe indipendenti e nuclei in tempo reale. I comandi Simula esplosione, Congela/riprendi ricomposizione, Forza ricomposizione e Ripristina simulazione sono transitori: non riprodurli al login o importando un profilo.
- **Preset**: Classic (nessuna decomposizione), Silk (seta), Cosmic (nuclei e orbite), Chaos (turbolenza e persistenza), Harmony (risonanza), Supernova (dispersione e onda inversa), Organic (adattiva), Sandbox (gioco e ripristino manuale), Custom (controllo completo). Conservare esportazione/importazione, vecchi profili e traduzione italiana.

## Regolazioni per modalità e comandi fra processi

I parametri della modalità sono moltiplicatori da 0,1× a 3×. Magnetica regola l’attrazione, Cerniera la velocità dal punto di origine verso i bordi, Gravitazionale la forza verso i nuclei, Risonanza la sincronizzazione, Onda inversa la velocità dai bordi all’origine, Evolutiva lo scambio fra stringhe. Ibrida usa attrazione, sincronizzazione e cerniera. Casuale conserva le regolazioni per il metodo estratto; Adattiva e Personalizzata le combinano. Solo Personalizzata usa anche il mixer. Organic avvia la modalità Adattiva. Se nessuna scala è selezionata resta la risposta diretta locale.

Applicare le impostazioni prima di usare i comandi: il pannello invia la richiesta al processo del desktop tramite il bus di sessione, senza salvarla nel profilo. Se il renderer non è disponibile o non è abilitato, il pannello lo segnala. Il test `xmb_entropy_controls` apre pannello e renderer in processi distinti su un bus privato e controlla la liberazione dei filamenti.

## Sette fasi e criteri di verifica

1. **Geometria**: strisce indipendenti reali, separazione visibile in Y e Z; mantenere il renderer ordinario quando non necessarie. Provare differenze di risoluzione e la transizione di ritorno.
2. **Fisica**: passo deterministico, stato finito, vicinato limitato, entropia multilivello e assenza di crescita illimitata. Verificare assenza di residui a riposo.
3. **Distruzione e gioco**: verificare origine, propagazione sui bordi, gesto sul piano intero o già danneggiato, pausa, ripresa, persistenza, interazione con particelle e assenza di richiamo elastico.
4. **Ricomposizione**: provare tutte le modalità, ritorno esatto al piano, casualità riproducibile, interruzione locale e forzatura in Sandbox.
5. **Fenomeni e mixer**: confronti con opzioni disattivate, estremi dei pesi, sistemi a più flussi e assenza di ricorsione incontrollata.
6. **Interfaccia**: valori predefiniti innocui, messaggi italiani, profili, prova dei pulsanti e delle metriche. Non modificare la configurazione reale per i test.
7. **Prestazioni e distribuzione**: verificare build e CTest, prova grafica, rilascio risorse, desktop collegato con frequenze diverse, compatibilità con pausa e risparmio energetico, installazione locale e verifica del plugin effettivamente caricato. Distinguere le prove di simulazione dalla verifica visiva sui monitor fisici.
