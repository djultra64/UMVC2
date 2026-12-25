#!/usr/bin/env python3
"""The Training move list, ports/port/sdl/training_moves.inc, from the game's own command tables.

    training_moves.py            write the .inc
    training_moves.py --check    compare it, for the tests

LIST below only names the moves and gives their order. The stick, the buttons, the stance and the
gauge levels are read from the com_ tables and their check routines in src/. A table or a
check that no line covers is an error, so a new command cannot be missed. The commands that no
table holds are written out after '=', with the routine that reads them; test_training_moves.c
runs the ones of Yun, Maki and Vega through their readers.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / 'ports/port/sdl/training_moves.inc'

# NAME | com_ tables without the prefix | notes      GROUND drops the AIR OK that the flags suggest
# NAME | =INPUT | routine or table | levels
# 'U:' and 'O:' start a line for one mode only.
LIST = r'''
[00 RYU]
HADOUKEN | hadou jhadou
SHORYUKEN | shouryu
TATSUMAKI SENPUUKYAKU | tatsu jtatsu
SHINKUU HADOUKEN | shinkuu
SHINKUU TATSUMAKI SENPUUKYAKU | shinkuu_tatsu
SHIN SHORYUKEN | shin_shouryu
[01 ZANGIEF]
DOUBLE LARIAT | =PP (AIR OK UNLESS MECHA) | lariat_ck mecha_lariat_ck
QUICK DOUBLE LARIAT | =KK (AIR OK UNLESS MECHA) | qlariat_ck mecha_qlariat_ck
SPINNING PILE DRIVER | screw
FLYING POWERBOMB | powerbomb
AERIAL RUSSIAN SLAM | russian
BANISHING FLAT | banish | NOT MECHA
VODKA FIRE | vodka | MECHA
COMMAND THROW | catch | CLOSE
IRON BODY / MECHA ZANGIEF | iron
FINAL ATOMIC BUSTER | fab
ULTRA FINAL ATOMIC BUSTER | uab | NOT MECHA
SIBERIAN BLIZZARD | blizzard | MECHA
[02 GUILE]
SONIC BOOM | sonic
SOMERSAULT KICK | smr
AIR SOMERSAULT KICK | jsmr
SOMERSAULT STRIKE | strike
SONIC HURRICANE | hurricane
CROSSFIRE ASSAULT | crossfire
[03 MORRIGAN]
SOUL FIST | soul jsoul
SHADOW BLADE | blade jblade
VECTOR DRAIN | vector
SHELL KICK | shell
FINISHING SHOWER | shower
SILHOUETTE BLADE | silhouette
DARKNESS ILLUSION | illusion
[04 ANAKARIS]
COFFIN DANCE | coffin
ROYAL JUDGEMENT | judgement
COBRA BLOW | cobra
MUMMY DROP | mummy
PHARAOH MAGIC | magic
PHARAOH COBRA THROW | cobras
PHARAOH ILLUSION | illusion
COFFIN FALL | coffins
[05 STRIDER HIRYU]
AME NO MURAKUMO | murakumo
EXCALIBUR | jexcalibur
GRAM | gram jgram
LOW GRAM | lgram
VAJRA | vajra
WARP | warp
KABE HARI TSUKI | kabe
FORMATION A | formation_a
FORMATION B | formation_b | GROUND
FORMATION C | formation_c
RAGNAROK | ragnarok
LEGION | legion
OUROBOROS | ouroboros
[06 CYCLOPS]
OPTIC BLAST | blast
OPTIC SWEEP | sweep
GENE SPLICE | gene
CYCLONE KICK | cyclone
RUNNING NECKBREAKER | neckbreaker
RAPID PUNCHES | rapid
COMMAND THROW | catch | CLOSE
MEGA OPTIC BLAST | mega
SUPER OPTIC BLAST | super
[07 WOLVERINE]
BERSERKER BARRAGE | barrage
TORNADO CLAW | tornado
BERSERKER SLASH | slash
DRILL CLAW | =DIRECTION + HP+LK (AIR OK) | drill_ck
BERSERKER BARRAGE X | barrage_x
WEAPON X | weapon_x
FATAL CLAW | fatal
BERSERKER CHARGE | charge
[08 PSYLOCKE]
PSY-BLAST | blast
PSY-BLADE | spin
NINJUTSU | ninjitsu
LEAPING SLASH | leap
PSY-THRUST | thrust
PSY-MAELSTROM | maelstrom
KOCHO-GAKURE | butterfly
[09 ICEMAN]
ICE BEAM | beam jbeam
ICE AVALANCHE | avalanche
ICE FIST | fist
ARCTIC ATTACK | arctic
[0a ROGUE]
REPEATING PUNCHES | repeat
RISING REPEATING PUNCHES | rising
DIVE PUNCH | dive
POWER DRAIN | drain
LEAP | leap | KEN'S POWER
BERSERKER BARRAGE | leap | WOLVERINE'S POWER
CANNON SPIKE | leap | CAMMY'S POWER
SCREW PILEDRIVER | screw | ZANGIEF'S POWER
GOODNIGHT SUGAH | sugah
U:SOLO FINISHER | solo
SHUN GOKU SATSU | shungoku | AKUMA'S POWER
[0b CAPTAIN AMERICA]
SHIELD SLASH | slash
STARS & STRIPES | stars
CHARGING STAR | charge
ROLL | cartwheel
FINAL JUSTICE | justice
HYPER STARS & STRIPES | hstars
HYPER CHARGING STAR | hcharge
[0c SPIDER-MAN]
WEB BALL | webball
SPIDER STING | sting
WEB SWING | swing
WEB THROW | webthrow
MAXIMUM SPIDER | maximum
CRAWLER ASSAULT | crawler
ULTIMATE WEB THROW | hwebthrow
[0d HULK]
GAMMA SLAM | slam
GAMMA CHARGE | charge
GAMMA CHARGE, UPWARD | ucharge
GAMMA TORNADO | tornado
GAMMA WAVE | wave
GAMMA QUAKE | quake
GAMMA CRUSH | crush
[0e VENOM]
VENOM FANG | fang
VENOM RUSH | rush
WEB THROW | webthrow
VENOM WEB | web
DEATH BITE | bite
[0f DOCTOR DOOM]
PLASMA BEAM | plasma
PHOTON SHOT | photon
MOLECULAR SHIELD | shield
FLIGHT | fly
PHOTON ARRAY | array
ELECTRIC CAGE | cage
SPHERE FLAME | flame
[10 TRON BONNE]
BEACON BOMB | beacon
BONNE STRIKE | strike
KOBUN LAUNCH | kobun
LUNCH RUSH | lunch
KING KOBUN | king
[11 JILL]
CHARGING STARS | stars
GRENADE LAUNCHER | grenade
RETURN FIRE | return
CERBERUS ESCAPE | cerberus
CROW ESCAPE | crow
ZOMBIE ESCAPE | zombie
HYPER CHARGING STARS | hstars
ROCKET LAUNCHER | rocket
TYRANT ESCAPE | tyrant
TYRANT ESCAPE, FINISH | tyrant_shot | GROUND,WHILE TYRANT HOLDS
[12 HAYATO]
SHIDEN | shiden
GUREN | guren
BYAKKOU HOU | byakko
RASETSU ZAN | rasetsu
ENGETSU | engetsu
PLASMA FIELD | field
BLACK HAYATO | black
[13 RUBY HEART]
SCHWARZAILE | schwarz
SUBLIMATION | sublimation
FANTOME | fantome
RAFALE CANNON | rafale
FLAMMEILE | flammeile
PARE-TONN'RE | paretonnre
MILLE FANTOMES | mille
TOUR DE MAGIE | magie
[14 SONSON]
SHIENBU | shienbu
SEITEN RENGEKI | seiten
FUUSETSU ZAN | fuusetsu
WALL WALK | wall
HOFUKU ZENSHIN | hofuku
KINGIN NO HISAGO | hisago
TENCHI TSUUKAN | tenchi
POW | pow
EN'OU | enou
[15 AMINGO]
KAZE NO SAKEBI | kaze
DAICHI NO KODOMO | daichi
DAICHI NO KODOMO, CAPTURE | daichi_catch
MIDORI NO KANKI | midori
TAIYOU NO MEGUMI | taiyou
SHOKUBUTSU NO OKITE | okite
[16 MARROW]
BONE-MERANG | bone
TOWERING SPINE | spine
RICOCHET SLASH | ricochet
RIDE AND SLASH | ride
STINGER BONES | stinger
BONE BURST | burst
[17 CABLE]
VIPER BEAM | viper
PSIMITAR | psimitar
CRACKDOWN | crackdown
ELECTRAP | electrap
PSY-CHARGE | psycharge
HYPER VIPER BEAM | hviper
TIME FLIP | timeflip
[18 ABYSS]
[19 ABYSS]
[1a ABYSS]
[1b CHUN-LI]
KIKOU KEN | kikou
HYAKURETSUKYAKU | hyakuretsu
TENSHOUKYAKU | tenshou
SEN'EN SHUU | senen
KIKOUSHOU | kikoushou
SENRETSUKYAKU | senretsu
HAZAN TENSHOUKYAKU | hazan
[1c MEGA MAN]
MEGA BUSTER, CHARGED | buster
MEGA UPPERCUT | upper
WEAPON ACTIVATION | item
SUMMON ROCK BALL | item_sel_ball
SUMMON TORNADO HOLD | item_sel_tornado
SUMMON LEAF SHIELD | item_sel_shield
HYPER MEGA MAN | hyper_rock
RUSH DRILL | drill
BEAT PLANE | beat
[1d ROLL]
ROLL BUSTER | buster
FLOWERS | flower
WEAPON ACTIVATION | item
SUMMON ROCK BALL | item_sel_ball
SUMMON TORNADO HOLD | item_sel_tornado
SUMMON LEAF SHIELD | item_sel_shield
HYPER ROLL | hyper_roll
RUSH DRILL | drill
BEAT PLANE | beat
[1e AKUMA]
GOU HADOUKEN | hadou
ZANKUU HADOUKEN | zankuu
GOU SHORYUKEN | shouryuu
TATSUMAKI ZANKUUKYAKU | tatsumaki jtatsumaki
TENMA KUUJINKYAKU | kuujin
ASHURA SENKUU, FORWARD | ashura
ASHURA SENKUU, BACK | ashura_b
JIGOKU GURUMA | catch | CLOSE
MESSATSU GOU HADOU | gou_hadou
MESSATSU GOU SHORYU | gou_shouryuu
MESSATSU GOU RASEN | gou_rasen
TENMA GOU ZANKUU | tenma
SHUN GOKU SATSU | shungoku
[1f B.B. HOOD]
SMILE & MISSILE | missile
SMILE & MISSILE, LOW | happy
SMILE & MISSILE, JUMP | missile_j
CHEER & FIRE, ANGLED | cheer
CHEER & FIRE, HORIZONTAL | cheer_k
SHYNESS & STRIKE | shyness
TELL ME WHY | tellme
COOL HUNTING | hunting
BEAUTIFUL MEMORY | memory
APPLE FOR YOU | apple
[20 FELICIA]
ROLLING BUCKLER | rolling
SAND SPLASH | sand
CAT SPIKE | spike
DELTA KICK | delta
HELL CAT | hellcat
DANCING FLASH | dancing
SUPER SAND SPLASH | ssand
PLEASE HELP ME | help
[21 CHARLIE]
SONIC BOOM | sonic
SOMERSAULT SHELL | smr
MOONSAULT SLASH | moonsault
SONIC BREAK | break
CROSSFIRE BLITZ | blitz
SOMERSAULT JUSTICE | justice
[22 SAKURA]
SHOUOUKEN | shouou jshouou
HADOUKEN | hadou jhadou
SHUNPUKYAKU | shunpu jshunpu
SHOUOUKEN | dshouou djshouou | DARK
HADOUKEN | dhadou djhadou | DARK
ASHURA SENKUU, FORWARD | ashura_f | DARK
ASHURA SENKUU, BACK | ashura_b | DARK
MIDARE ZAKURA | midare
SHINKUU HADOUKEN | shinkuu
HARU ICHIBAN | haru
O:DARK SAKURA / RETURN | dark
U:DARK SAKURA | dark | LV2
U:RETURN FROM DARK SAKURA | dark | DARK
MIDARE ZAKURA | dmidare | DARK
SHINKUU HADOUKEN | dshinkuu | DARK
SHUN GOKU SATSU | shungoku | DARK
[23 DAN]
GADOUKEN | gadou
KOURYUUKEN | kouryuu
DANKUUKYAKU | danku jdanku
PREMIUM SIGN | sign
ZENTEN CHOUHATSU | zenten
KOUTEN CHOUHATSU | kouten
SHINKUU GADOUKEN | shinkuu
KOURYUU REKKA | rekka
HISSHOU BURAIKEN | buraiken
CHOUHATSU DENSETSU | densetsu
OTOKO MICHI | otoko
[24 CAMMY]
SPIRAL ARROW | arrow
CANNON SPIKE | spike
CANNON DRILL | drill
CANNON STRIKE | strike
AXLE SPIN KNUCKLE | knuckle
CANNON REVENGE | revenge
HOOLIGAN COMBINATION | hooligan
HOOLIGAN, THROW | =P (CLOSE DURING HOOLIGAN) | hooligan_jump
HOOLIGAN, KICK | =K (DURING HOOLIGAN) | hooligan_jump
SPIN DRIVE SMASHER | smasher
REVERSE SHAFT BREAKER | shaft
KILLER BEE ASSAULT | killerbee
[25 DHALSIM]
YOGA FIRE | fire
YOGA FLAME | frei
YOGA BLAST | brast
YOGA TELEPORT, FORWARD MOTION | teleport_0 teleport_2
YOGA TELEPORT, BACK MOTION | teleport_1 teleport_3
YOGA FLOAT | float
COMMAND THROW | catch | CLOSE
YOGA INFERNO | inferno
YOGA STRIKE | strike
[26 M. BISON]
PSYCHO SHOT | shot
PSYCHO FIELD | field
DOUBLE KNEE PRESS | knee
O:HEAD PRESS | head
U:HEAD PRESS | head | KEEP UP HELD
O:SOMERSAULT SKULL DIVER | skull
U:SOMERSAULT SKULL DIVER | skull | KEEP UP HELD
BISON WARP | warp
FLIGHT | fly
PSYCHO CRUSHER | crusher
KNEE PRESS NIGHTMARE | nightmare
PSYCHO EXPLOSION | explosion
[27 KEN]
HADOUKEN | hadou
SHORYUKEN | shouryuu
TATSUMAKI SENPUUKYAKU | tatsumaki jtatsumaki
ZENPOU TENSHIN | zenpou
SHORYU REPPA | reppa
SHINRYUKEN | shinryuu
SHIPPUU JINRAIKYAKU | shippu
[28 GAMBIT]
KINETIC CARD | card jcard
TRICK CARD | trick
CAJUN SLASH | slash slash2
CAJUN STRIKE | strike
CAJUN ESCAPE | escape
ROYAL FLUSH | royal
CAJUN EXPLOSION | explosion
CAJUN EXPLOSION, FORWARD | explosion_f
[29 JUGGERNAUT]
EARTHQUAKE PUNCH | quake
JUGGERNAUT PUNCH | punch
JUGGERNAUT BODY PRESS | press
CYTORRAK POWER-UP | powerup
JUGGERNAUT HEADCRUSH | headcrush
[2a STORM]
TYPHOON | typhoon
DOUBLE TYPHOON | dtyphoon
LIGHTNING SPHERE | jsphere
LIGHTNING ATTACK | =DIRECTION + HP+LK (AIR OK) | lattack_ck
FLIGHT | fly
LIGHTNING STORM | lstorm
HAIL STORM | hail
[2b SABRETOOTH]
BERSERKER CLAW | berserk
WILD FANG | fang
BIRDIE | birdie
BERSERKER CLAW X | clawx
WEAPON X RUSH | weapon
HYPER BIRDIE | hbirdie
[2c MAGNETO]
EM DISRUPTOR | disrupt
HYPER GRAV | grav
MAGNETIC BLAST | jblast
MAGNETIC FORCEFIELD | field
FLIGHT | fly
MAGNETIC SHOCKWAVE | shock
MAGNETIC TEMPEST | tempest
[2d SHUMA-GORATH]
MYSTIC STARE | stare
MYSTIC SMASH | smash
DEVITALIZATION | devital
HYPER MYSTIC SMASH | hsmash
CHAOS DIMENSION | chaos
[2e WAR MACHINE]
SHOULDER CANNON | cannon
SHOULDER CANNON, CROUCHING | ccannon
REPULSOR BLAST | repulsor
SMART BOMB | =HP+LK (AIR OK) | bomb_ck
FLIGHT | fly
PROTON CANNON | proton
WAR DESTROYER | destroyer
[2f SILVER SAMURAI]
SHURIKEN | shuriken
HYAKURETSUTOU | rapid
HYAKURETSUTOU, MASH | rapid_rapid
HYAKURETSUTOU, RUNNING | dash | DURING HYAKURETSUTOU
RAIMEIKEN | raimei
CHO-SHURIKEN | hshuriken | GROUND,AIR WITH TOKI-RAI
TOKI-RAI | elem_p
TOKI-HYO (LK) / TOKI-EN (HK) | elem_k
[30 OMEGA RED]
CARBONADIUM COIL | coil coil2
KUUCHUU CARBONADIUM COIL | jcoil jcoil2
OMEGA STRIKE | strike strike2
OMEGA DESTROYER | destroyer jdestroyer
[31 SPIRAL]
DANCING SWORD | sword
TSURUGI TOBASHI | tobashi
TELEPORT DANCE | tele | GROUND,HK ONLY IN AIR
SIX-HAND GRAPPLE | grapple
STAMPEDE SWORD | stampede
POWER DANCE | power
SPEED DANCE | speed
METAMORPHOSE | metamor
[32 COLOSSUS]
POWER TACKLE | tackle
GIANT SWING | swing
SUPER DIVE | dive
SUPER ARMOR | armor
[33 IRON MAN]
UNIBEAM | unibeam
REPULSOR BLAST | repulsor
SMART BOMB | =HP+LK (AIR OK) | bomb_ck
FLIGHT | fly
PROTON CANNON | proton
[34 SENTINEL]
ROCKET PUNCH | rocket j_rocket
ROCKET PUNCH, STRONGEST | rocket2 j_rocket2
SENTINEL FORCE | force
FLIGHT | fly
PLASMA STORM | plasma
HYPER SENTINEL FORCE | hforce
HARD DRIVE | hdrive
[35 BLACKHEART]
DARK THUNDER | thunder
INFERNO | inferno
HEART OF DARKNESS | heart
ARMAGEDDON | armageddon
JUDGEMENT DAY | judgement
[36 THANOS]
TITAN CRUSH | titan
DEATH SPHERE | sphere
POWER GEM | power
GAUNTLET SPACE | space
GAUNTLET REALITY | reality
SOUL GEM | soul
[37 JIN]
SAOTOME TYPHOON | typhoon
SAOTOME DYNAMITE | dynamite
SAOTOME CRASH | crush
BLODIA PUNCH | blodia
SAOTOME CYCLONE | cyclone
BLODIA VULCAN | vulcan
[38 CAPTAIN COMMANDO]
CAPTAIN FIRE | fire jfire
CAPTAIN CORRIDOR | corridor
CAPTAIN KICK | kick
COMMANDO STRIKE | strike strike_pk
CAPTAIN SWORD | sword
CAPTAIN STORM | storm
[39 BONE WOLVERINE]
BERSERKER BARRAGE | berserker
TORNADO CLAW | tornado
DRILL CLAW | =DIRECTION + HP+LK (AIR OK) | drill_ck
BERSERKER BARRAGE X | berserker_x
WEAPON X | weapon_x
[3a SERVBOT]
KOBUN FIRE | fire
BULL MOVER | bull
ENGO KOUGEKI, PUNCH | engo
ENGO KOUGEKI, KICK | engo_k
PAPER PLANES | plane
LUNCH RUSH | lunch
KING KOBUN | king
[3b KYOSUKE kyosuke]
CROSS CUTTER | cutter jcutter
LIGHTNING UPPER | upper
GENEI KICK | genei jgenei
SHADOW BREAKER | hop
SUPER CROSS CUTTER | scutter
SUPER LIGHTNING UPPER | supper
DOUBLE GENEI KICK | dgenei
FINAL SYMPHONY | grab
[3d YUN yun]
ZESSHOU HOHOU | =236 + P | yun_command
SENKYUUTAI | =236 + K | yun_command
TETSUZAN KOU | =623 + P | yun_command
KOBOKUSHI | =214 + P | yun_command
KOBOKUSHI, FEINT | =214 + PP | yun_command
ZENPOU TENSHIN | =63214 + K (CLOSE) | yun_command
SOURAI RENGEKI | =236 + PP | yun_command | 1
RAISHIN MAHHAKEN | =236 + KK | yun_command | 1
YOU HOU | =LV3 623 + PP | yun_command | 3
HITEN SOURYUJIN | =LV3 AIR 214 + KK | yun_command | 3
[3f MAKI maki_cmd]
GENKO | =236 + P | maki_command
HAYAGAKE | =236 + K | maki_command
SAKA HAYAGAKE | =214 + K | maki_command
HAYAGAKE, STOP / SLIDE / HOP | =LK/KK/HK (WHILE RUNNING) | maki_followup
TENGU DAOSHI | =AIR 41236 + P (CLOSE) | maki_command
HASSOU | =AIR 214 + P OR K (AT A WALL) | maki_command
REPPU KYAKU | =KK (COSTS LIFE) | maki_command
AJISAI | =236 + PP | maki_command | 1
TESSHIN | =236 + KK, THEN K | maki_command | 1
RAKUYO | =214 + PP (CLOSE, AIR OK) | maki_command | 1
[41 VEGA vega]
ROLLING CRYSTAL FLASH | =CHARGE 46 + P | vega_charge_rules
SKY HIGH CLAW | =CHARGE 28 + P | vega_charge_rules
FLYING BARCELONA ATTACK | =CHARGE 28 + K, THEN P | vega_charge_rules
IZUNA DROP | =DIRECTION + P (CLOSE, IN BARCELONA) | vg_barcelona
SCARLET TERROR | =CHARGE 16 + K | vega_charge_rules
BACK SLASH | =PP | vg_commands
SHORT BACK SLASH | =KK | vg_commands
ROLLING IZUNA DROP | izuna
SCARLET MIRAGE | mirage
BLOODY HIGH CLAW | bloody | WITH CLAW
AIR IZUNA DROP | drop | CLOSE,ONE BAR
'''

# Tables of a playable fighter that never run: nothing outside their own line may name them.
UNUSED = {
    0x08: 'chouhatsu leap_2', 0x17: 'viper_0 viper_1 viper_2', 0x1b: 'shichisei', 0x1f: 'sp02',
    0x23: 'jburaiken', 0x29: 'sp08', 0x2f: 'bushin', 0x31: 'hmetamor', 0x39: 'slash fatal charge',
}
# Read, but with nothing of their own to list: the Genei Kick's motion after a hit of the Upper.
SAME = {0x3b: 'genei_follow'}
# Dark Sakura's sequence is one word short in src/. The source the build makes from it has KEY_HP there.
SHORT = {(0x22, 'shungoku'): 'KEY_HP'}

STICK = {'KEY_DOWN': 2, 'KEY_UP': 8, 'KEY_BACK': 4, 'KEY_FORWARD': 6, '0x0000': 5,
         'KEY_DOWN | KEY_BACK': 1, 'KEY_DOWN | KEY_FORWARD': 3, 'KEY_UP | KEY_BACK': 7, 'KEY_UP | KEY_FORWARD': 9}
BUTTON = {'KEY_PUNCH': 'P', 'KEY_KICK': 'K', 'KEY_ATCK': 'P OR K', 'KEY_LP': 'LP', 'KEY_HP': 'HP', 'KEY_LK': 'LK',
          'KEY_HK': 'HK', 'KEY_START': 'TAUNT', 'KEY_HP | KEY_LK': 'HP+LK'}
READERS = {'nml': 'motion', 'back': 'motion', 'seq': 'sequence', 'tame': 'charge', 'rot': 'circle', 'renda': 'mash', 'hold': 'hold'}
SHARED = re.compile(r'pl_\w+|snapback_ck|chouhatsu_ck')


class Fighter:
    def __init__(self, ident, name, stem):
        self.id, self.name, self.moves = ident, name, []
        path = ROOT / 'src' / f's_{stem}.c'
        text = path.read_text(encoding='utf-8')
        self.path = path.name
        self.tables = {}
        for m in re.finditer(r'^static Uint16 com_(\w+)\[\]\s*=\s*\{([^}]*)\}', text, re.M):
            self.tables[m[1]] = [' '.join(w.split()) for w in m[2].split(',')]
        self.functions, name, body = {}, None, []
        for line in text.split('\n'):
            if name is None:
                m = re.match(r'(?!typedef)[A-Za-z][\w \t*]*?\b(\w+)\([^;]*$', line)
                if m:
                    name, body = m[1], []
            else:
                body.append(line)
                if line.startswith('}'):
                    self.functions[name] = '\n'.join(body)
                    name = None
        self.headers = ''
        for h in {'yun': ['yun_command'], 'maki_cmd': ['maki_command'], 'vega': ['vega_charge', 'vega_moves'],
                  'kyosuke': ['kyosuke_moves']}.get(stem, []):
            self.headers += (ROOT / 'ports/port/include' / f'{h}.h').read_text(encoding='utf-8')

    def fail(self, what):
        raise SystemExit(f'{self.path} ({self.name}): {what}')

    def users(self, com):
        """The routines that check a table, but not the ones for a delayed hyper."""
        return {n: b for n, b in self.functions.items() if re.search(rf'\bcom_{com}\b', b) and not re.search(r'delay', n)}

    def levels(self, com, body, attr):
        found = {1 for _ in re.finditer(r'!\s*\*pl_w->gauge_level', body)}
        found |= {int(n) for n in re.findall(r'\*pl_w->gauge_level < (\d+)', body)}
        if 'DARK_FORM_COST : 3' in body:
            found = {3}
        if re.search(r'tyrant_shot', com) and '&& *pl_w->gauge_level' in body:
            found = {1}
        if self.id >= 59:
            found = {1} if 'COM_HYPER' in attr else set()
            if self.tables[com][2] == 'KY_SP_GRAB':
                found = {int(re.search(r'KY_SYMPHONY_COST = (\d+)', self.headers)[1])}
        if len(found) > 1 or ('COM_HYPER' in attr) > bool(found):
            self.fail(f'com_{com}: levels {found}')
        return found.pop() if found else 0

    def read(self, com):
        """(stick, buttons, stances, levels) of one table"""
        if com not in self.tables:
            self.fail(f'no table com_{com}')
        words, users = self.tables[com], self.users(com)
        if not users:
            self.fail(f'com_{com} is never checked')
        body = '\n'.join(users.values())
        kinds = {READERS[k] for k in re.findall(rf'\bcom_(\w+?)_ck\( ?pl_w, com_{com}\b', body) if k in READERS}
        kinds |= {'motion'} if re.search(r'com_nml_ck\( ?(pl_w, com,|w, com_)', body) or self.id == 59 else set()
        if len(kinds) != 1:
            self.fail(f'com_{com}: read as {kinds}')
        kind, attr, count, rest = kinds.pop(), words[1], int(words[0]), words[4:]
        both = 'COM_ALL_SW' in attr
        short = SHORT.get((self.id, com))
        if short:
            rest.append(short)

        def button(word):
            b = BUTTON[word]
            return b if '+' in b or not both else b * 2
        if kind == 'motion':
            if len(rest) != count + 1:
                self.fail(f'com_{com}: {count} steps')
            stick, press = ''.join(str(STICK[w]) for w in rest[:-1]), button(rest[-1])
        elif kind == 'charge':
            stick, press = 'CHARGE ' + ''.join(str(STICK[w]) for w in rest[:2]), button(rest[2])
        elif kind == 'circle':
            if count != 4:
                self.fail(f'com_{com}: {count} quarters')
            stick, press = 'FULL CIRCLE', button(rest[0])
        elif kind == 'mash':
            stick, press = 'MASH', button(rest[0])
        elif kind == 'hold':
            stick, press = 'HOLD', button(rest[0])
        else:
            if len(rest) != count + 1:
                self.fail(f'com_{com}: {count} words')
            stick, press = ' '.join(str(STICK[w]) if w in STICK else BUTTON[w] for w in rest), ''
        if re.search(r'sw_on_ck\( pl_w, 0x0300.*sw_on_ck\( pl_w, 0x0060', body):
            press = 'PP OR KK'
        if 'COM_NO_SW' in attr:
            press = ''
        ground, air = 'COM_AIR' not in attr, 'COM_GROUND' not in attr
        if re.search(r'if\( pl_w->pl_stance == STANCE_AIR \) return 0', body):
            air = False
        return stick, press, (ground, air), self.levels(com, body, attr)

    def add(self, line):
        mode = 3
        if line[1] == ':':
            mode, line = {'O': 1, 'U': 2}[line[0]], line[2:]
        name, source, *more = [p.strip() for p in line.split('|')]
        if source.startswith('='):
            readers = more[0].split()
            for reader in readers:
                if reader not in self.functions and not re.search(rf'\b{reader}\b', self.headers):
                    self.fail(f'no {reader} for {name}')
            self.moves.append((name, source[1:], int(more[1]) if len(more) > 1 else 0, mode, [], readers))
            return
        notes = more[0].split(',') if more else []
        coms = source.split()
        found = [self.read(c) for c in coms]
        if len({f[0] for f in found}) != 1 or len({f[3] for f in found}) != 1:
            self.fail(f'{name}: {coms} are different commands')
        stick, levels = found[0][0], found[0][3]
        press = ' OR '.join(dict.fromkeys(f[1] for f in found if f[1]))
        ground, air = any(f[2][0] for f in found), any(f[2][1] for f in found)
        if 'GROUND' in notes:
            if not air:
                self.fail(f'{name}: already on the ground only')
            notes.remove('GROUND')
            air = False
        if 'LV2' in notes:
            if not re.search(r'DARK_FORM_COST = 2\b', (ROOT / 'src' / self.path).read_text(encoding='utf-8')):
                self.fail(f'{name}: DARK_FORM_COST')
            notes.remove('LV2')
            levels = 2
        if ground and air:
            notes.append('AIR OK')
        if stick in ('MASH', 'HOLD'):
            text = f'{stick} {press}' + (', RELEASE' if stick == 'HOLD' else '')
        else:
            text = stick + (f' + {press}' if press else '')
        text = ('' if ground else 'AIR ') + text
        text = (f'LV{levels} ' if levels > 1 else '') + text + (f' ({", ".join(notes)})' if notes else '')
        self.moves.append((name, text, levels, mode, coms, []))

    def check(self):
        listed = {c for m in self.moves for c in m[4]}
        unused = set(UNUSED.get(self.id, '').split())
        same = set(SAME.get(self.id, '').split())
        for c in unused:
            if c not in self.tables or self.users(c):
                self.fail(f'com_{c} is in use')
        missing = set(self.tables) - listed - unused - same
        if missing:
            self.fail(f'no name for {sorted(missing)}')
        readers = {r for m in self.moves for r in m[5]}
        main = next((b for n, b in self.functions.items() if re.fullmatch(r'pl\w\w_com_ck', n)), '')
        for n in re.findall(r'\b(\w+_ck)\( pl_w', main):
            if not SHARED.fullmatch(n) and n not in readers and n in self.functions and \
                    not any(re.search(rf'\bcom_{c}\b', self.functions[n]) for c in listed) and n != 'com_nml_ck':
                self.fail(f'{n} is not listed')
        for bit in 1, 2:
            order = [bool(m[2]) for m in self.moves if m[3] & bit]
            if order != sorted(order):
                self.fail('a special after a hyper combo')
            seen = [(m[0], m[1]) for m in self.moves if m[3] & bit]
            if len(seen) != len(set(seen)):
                self.fail('the same line twice')
        for m in self.moves:
            if len(m[0]) > 36 or len(m[1]) > 44 or not re.fullmatch(r"[A-Z0-9 +/&,.'()-]+", m[0] + m[1]):
                self.fail(f'does not fit the picture: {m[:2]}')


def fighters():
    out, now = [], None
    for line in LIST.strip().split('\n'):
        if line.startswith('['):
            m = re.fullmatch(r'\[(\w\w) (.+?)(?: ([a-z_]+))?\]', line)
            now = Fighter(int(m[1], 16), m[2], m[3] or f'pl{m[1]}')
            out.append(now)
        else:
            now.add(line)
    for f in out:
        if f.moves:
            f.check()
    return out


def generate():
    out = ['/* Written by ports/port/tools/training_moves.py from the command tables. Change LIST there, then run it. */\n']
    rows = []
    for f in fighters():
        lists = []
        if f.moves:
            split = any(m[3] != 3 for m in f.moves)
            for bit, tag in ((1, 'o'), (2, 'u')) if split else ((3, ''),):
                moves = [m for m in f.moves if m[3] & bit]
                label = f'training_moves_{f.id:02x}{tag}'
                out.append(f'static const TrainingMove {label}[] = {{')
                out += [f'    {{ "{m[0]}", "{m[1]}", {m[2]} }},' for m in moves]
                out.append('};')
                lists.append((label, len(moves)))
        a, b = (lists * 2)[:2] if lists else (('0', 0), ('0', 0))
        rows.append(f'    [{f.id}] = {{ "{f.name}", {{ {a[0]}, {b[0]} }}, {{ {a[1]}, {b[1]} }} }},')
    out.append('\nstatic const TrainingFighter training_fighters[] = {')
    return '\n'.join(out + rows + ['};', ''])


def main():
    text = generate()
    if sys.argv[1:] == ['--check']:
        if not OUT.exists() or OUT.read_text(encoding='utf-8') != text:
            raise SystemExit(f'{OUT.name} is old: run {Path(__file__).name}')
    elif sys.argv[1:] == ['--print']:
        for f in fighters():
            print(f'{f.id:02x} {f.name}')
            for m in f.moves:
                print(f'   {" OU*"[m[3]]} {m[2]} {m[0]:36} {m[1]}')
    elif sys.argv[1:]:
        raise SystemExit(__doc__)
    else:
        OUT.write_text(text, encoding='utf-8')


main()
