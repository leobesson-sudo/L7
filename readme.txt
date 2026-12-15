OBJECTIU
Prototip de control d'una pinça robòtica amb el PIC18F45K22 i una pantalla GLCD de 128 x 64 píxels. El projecte funciona amb una freqüència de rellotge de 10 MHz.

CONTROLS
RA0: potenciòmetre de posició desitjada.
RA1: potenciòmetre de posició real.
RC0: obrir la pinça (mantenir premut).
RC1: tancar la pinça (mantenir premut).
RC2: canvi entre mode manual i automàtic.
RC3: canvi entre control local i remot.
RC4: canvi entre pantalla de diagnòstic i pantalla gràfica.
RE0: LED que indica l'ordre d'obertura.
RE1: LED que indica l'ordre de tancament.

FUNCIONAMENT
En iniciar la simulació es mostra la pantalla de presentació durant un segon. El sistema comença en mode local i manual, amb la pantalla de diagnòstic.

En mode local manual, els botons RC0 i RC1 controlen l'obertura i el tancament respectivament. Si es premen tots dos o no se'n prem cap, la pinça s'atura.

En mode local automàtic, el PIC compara la posició desitjada amb la posició real. Activa la sortida corresponent fins que la diferència és de 10 unitats del convertidor A/D o menys. El potenciòmetre RA1 es modifica manualment durant la simulació per representar el moviment físic de la pinça. Els LED representen les ordres al motor, no un motor simulat.

En mode remot, les sortides queden desactivades. La comunicació amb el PC queda pendent de les pràctiques posteriors.

La pantalla de diagnòstic mostra els valors del convertidor A/D (0-1023) i l'estat del sistema. La pantalla gràfica representa la posició real de la pinça i mostra els percentatges d'obertura. El Timer0 proporciona una base de temps d'aproximadament 10 ms per a l'antirebot dels botons de canvi d'estat i l'actualització de la pantalla cada 50 ms aproximadament. Només es repinten els elements que canvien, excepte quan es canvia de pantalla.

ESTRUCTURA DEL CODI
main.c: inicialització i bucle principal.
gripper.h: declaracions de les funcions públiques gripperInit() i gripperUpdate().
gripper.c: configuració dels perifèrics, lectura dels sensors, màquines d'estats, control de la pinça i actualització de la pantalla.
GLCD.c, GLCD.h, ascii.h i config.h: fitxers del projecte base.