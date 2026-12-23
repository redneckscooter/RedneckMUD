/*
 * Functional Shaman spell effects.  These are deliberately conservative
 * equivalents for the Abandoned Realms ability names; they use existing
 * affect, healing, damage, and recall systems.
 */
#include "conf.h"
#include "sysdep.h"
#include "structs.h"
#include "utils.h"
#include "comm.h"
#include "spells.h"
#include "handler.h"
#include "fight.h"
#include "class.h"

static void shaman_affect(struct char_data *victim, int spellnum,
                          int location, int modifier, int duration)
{
  struct affected_type af;
  if (!victim || affected_by_spell(victim, spellnum))
    return;
  new_affect(&af);
  af.spell = spellnum;
  af.location = location;
  af.modifier = modifier;
  af.duration = duration;
  affect_to_char(victim, &af);
}

static void shaman_spell(int level, struct char_data *ch,
                         struct char_data *victim, int spellnum)
{
  int dam = 0, heal = 0, duration = MAX(2, level / 2);
  bool hostile = FALSE;

  if (!ch || !IS_SHAMAN(ch))
    return;
  if (!victim)
    victim = ch;

  switch (spellnum) {
  case SPELL_CAUSE_CONTINUAL: dam = dice(2, 4) + level / 2; hostile = TRUE; break;
  case SPELL_CAUSE_SERIOUS: dam = dice(4, 4) + level; hostile = TRUE; break;
  case SPELL_CAUSE_CRITICAL: dam = dice(6, 4) + level; hostile = TRUE; break;
  case SPELL_PLAGUE: case SPELL_DYSENTERY:
    dam = dice(3, 4) + level; hostile = TRUE; break;
  case SPELL_HEX: case SPELL_DETERIORATE: case SPELL_ENFEEBLEMENT:
  case SPELL_INSOMNIA: case SPELL_HEADSHRINKING: case SPELL_STIGMATIZE:
    hostile = TRUE; break;
  case SPELL_PHANTOM_GRASP: case SPELL_DEMONIC_PUSH:
  case SPELL_FLAY_HEALTH: case SPELL_BLASPHEMY: case SPELL_HYSTERIA:
  case SPELL_BANES:
    dam = dice(5, 4) + level; hostile = TRUE; break;
  case SPELL_FAERIE_FIRE: case SPELL_FAERIE_FOG:
    hostile = TRUE; break;
  case SPELL_CURE_SERIOUS: heal = dice(2, 8) + level / 2; break;
  case SPELL_FAST_HEALING: heal = dice(2, 6) + level; break;
  case SPELL_TRANCE: heal = dice(1, 8) + level / 2; break;
  case SPELL_CONVERSION: heal = dice(4, 8) + level; break;
  default: break;
  }

  if (hostile && victim == ch) {
    send_to_char(ch, "You cannot turn that power upon yourself.\r\n");
    return;
  }
  if (dam > 0) {
    dam = MIN(dam, MAX(10, level * 3));
    if (mag_savingthrow(victim, SAVING_SPELL, 0))
      dam /= 2;
    damage(ch, victim, dam, spellnum);
    if (GET_POS(victim) <= POS_DEAD)
      return;
  }
  if (heal > 0) {
    GET_HIT(victim) = MIN(GET_MAX_HIT(victim), GET_HIT(victim) + heal);
    update_pos(victim);
    send_to_char(victim, "A restorative spirit energy flows through you.\r\n");
  }

  switch (spellnum) {
  case SPELL_WEAKEN: case SPELL_ENFEEBLEMENT:
    shaman_affect(victim, spellnum, APPLY_STR, -2, duration);
    shaman_affect(victim, spellnum, APPLY_HITROLL, -2, duration);
    break;
  case SPELL_FAERIE_FIRE: case SPELL_FAERIE_FOG:
    shaman_affect(victim, spellnum, APPLY_AC, 20, duration);
    break;
  case SPELL_STIGMATIZE: case SPELL_HEX: case SPELL_INSOMNIA:
    shaman_affect(victim, spellnum, APPLY_HITROLL, -2, duration);
    break;
  case SPELL_PLAGUE: case SPELL_DYSENTERY: case SPELL_DETERIORATE:
    shaman_affect(victim, spellnum, APPLY_DAMROLL, -2, duration);
    shaman_affect(victim, spellnum, APPLY_STR, -1, duration);
    break;
  case SPELL_PROTECTION: case SPELL_PROTECTIVE_SHIELD:
    shaman_affect(victim, spellnum, APPLY_AC, -25, duration + 4);
    shaman_affect(victim, spellnum, APPLY_SAVING_SPELL, -1, duration + 4);
    break;
  case SPELL_DEMONIC_VISAGE: case SPELL_DARK_SHROUD:
    shaman_affect(victim, spellnum, APPLY_AC, -20, duration + 3);
    break;
  case SPELL_WEAPON_FREEING: case SPELL_FRENZY: case SPELL_WARCRY:
    shaman_affect(victim, spellnum, APPLY_HITROLL, 2, duration);
    shaman_affect(victim, spellnum, APPLY_DAMROLL, 2, duration);
    break;
  case SPELL_FRENZY:
    break;
  case SPELL_LESSER_BOON:
    shaman_affect(victim, spellnum, APPLY_HITROLL, 1, duration);
    shaman_affect(victim, spellnum, APPLY_DAMROLL, 1, duration);
    break;
  case SPELL_FAST_HEALING: case SPELL_TRANCE:
    shaman_affect(victim, spellnum, APPLY_SAVING_SPELL, -1, duration);
    break;
  case SPELL_PROTECTIVE_SHIELD:
    break;
  case SPELL_DEMONIC_PUSH: case SPELL_PHANTOM_GRASP:
    shaman_affect(victim, spellnum, APPLY_HITROLL, -2, duration);
    break;
  case SPELL_CURE_DISEASE:
    affect_from_char(victim, SPELL_PLAGUE);
    affect_from_char(victim, SPELL_DYSENTERY);
    send_to_char(victim, "The sickness leaves your body.\r\n");
    break;
  case SPELL_DISPEL_MAGIC:
    affect_from_char(victim, SPELL_CURSE);
    affect_from_char(victim, SPELL_POISON);
    affect_from_char(victim, SPELL_BLINDNESS);
    affect_from_char(victim, SPELL_WEAKEN);
    affect_from_char(victim, SPELL_HEX);
    affect_from_char(victim, SPELL_PLAGUE);
    affect_from_char(victim, SPELL_DYSENTERY);
    send_to_char(victim, "A cleansing wave of magic passes over you.\r\n");
    break;
  case SPELL_MASS_INVIS: case SPELL_DARK_SHROUD:
    SET_BIT_AR(AFF_FLAGS(victim), AFF_INVISIBLE);
    shaman_affect(victim, spellnum, APPLY_AC, -20, duration);
    break;
  case SPELL_ETHEREAL_PASSAGE:
    spell_recall(level, ch, victim, NULL);
    break;
  case SPELL_CONVERSION:
    GET_MANA(ch) = MIN(GET_MAX_MANA(ch), GET_MANA(ch) + level * 2);
    break;
  case SPELL_CAUSE_CONTINUAL: case SPELL_CAUSE_SERIOUS:
  case SPELL_CAUSE_CRITICAL: case SPELL_PHANTOM_GRASP:
  case SPELL_FLAY_HEALTH: case SPELL_BLASPHEMY:
  case SPELL_HYSTERIA: case SPELL_BANES: case SPELL_DEMONIC_PUSH:
    break;
  case SPELL_FAERIE_FIRE: case SPELL_FAERIE_FOG:
    send_to_char(victim, "A shimmering spirit-mark clings to you.\r\n");
    break;
  case SPELL_HEADSHRINKING:
    shaman_affect(victim, spellnum, APPLY_CON, -1, duration);
    break;
  case SPELL_DEMONIC_VISAGE:
    send_to_char(victim, "A dreadful visage shields you from harm.\r\n");
    break;
  case SPELL_PROTECTION: case SPELL_PROTECTIVE_SHIELD:
    send_to_char(victim, "A protective force surrounds you.\r\n");
    break;
  case SPELL_WEAPON_FREEING:
    send_to_char(victim, "Your weapon arm moves with supernatural freedom.\r\n");
    break;
  case SPELL_FRENZY: case SPELL_WARCRY:
    send_to_char(victim, "A battle-fury surges through your body.\r\n");
    break;
  case SPELL_LESSER_BOON:
    send_to_char(victim, "A modest ancestral boon strengthens you.\r\n");
    break;
  default:
    break;
  }
}

#define SHAMAN_WRAPPER(fn, id) \
void fn(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj) \
{ (void)obj; shaman_spell(level, ch, victim, id); }

SHAMAN_WRAPPER(spell_cause_continual, SPELL_CAUSE_CONTINUAL)
SHAMAN_WRAPPER(spell_cause_serious, SPELL_CAUSE_SERIOUS)
SHAMAN_WRAPPER(spell_faerie_fire, SPELL_FAERIE_FIRE)
SHAMAN_WRAPPER(spell_stigmatize, SPELL_STIGMATIZE)
SHAMAN_WRAPPER(spell_fast_healing, SPELL_FAST_HEALING)
SHAMAN_WRAPPER(spell_cause_critical, SPELL_CAUSE_CRITICAL)
SHAMAN_WRAPPER(spell_weaken, SPELL_WEAKEN)
SHAMAN_WRAPPER(spell_protection, SPELL_PROTECTION)
SHAMAN_WRAPPER(spell_cure_serious, SPELL_CURE_SERIOUS)
SHAMAN_WRAPPER(spell_plague, SPELL_PLAGUE)
SHAMAN_WRAPPER(spell_weapon_freeing, SPELL_WEAPON_FREEING)
SHAMAN_WRAPPER(spell_protective_shield, SPELL_PROTECTIVE_SHIELD)
SHAMAN_WRAPPER(spell_demonic_visage, SPELL_DEMONIC_VISAGE)
SHAMAN_WRAPPER(spell_faerie_fog, SPELL_FAERIE_FOG)
SHAMAN_WRAPPER(spell_hex, SPELL_HEX)
SHAMAN_WRAPPER(spell_dispel_magic, SPELL_DISPEL_MAGIC)
SHAMAN_WRAPPER(spell_frenzy, SPELL_FRENZY)
SHAMAN_WRAPPER(spell_trance, SPELL_TRANCE)
SHAMAN_WRAPPER(spell_warcry, SPELL_WARCRY)
SHAMAN_WRAPPER(spell_enfeeblement, SPELL_ENFEEBLEMENT)
SHAMAN_WRAPPER(spell_phantom_grasp, SPELL_PHANTOM_GRASP)
SHAMAN_WRAPPER(spell_cure_disease, SPELL_CURE_DISEASE)
SHAMAN_WRAPPER(spell_headshrinking, SPELL_HEADSHRINKING)
SHAMAN_WRAPPER(spell_lesser_boon, SPELL_LESSER_BOON)
SHAMAN_WRAPPER(spell_deteriorate, SPELL_DETERIORATE)
SHAMAN_WRAPPER(spell_demonic_push, SPELL_DEMONIC_PUSH)
SHAMAN_WRAPPER(spell_ethereal_passage, SPELL_ETHEREAL_PASSAGE)
SHAMAN_WRAPPER(spell_insomnia, SPELL_INSOMNIA)
SHAMAN_WRAPPER(spell_flay_health, SPELL_FLAY_HEALTH)
SHAMAN_WRAPPER(spell_dysentery, SPELL_DYSENTERY)
SHAMAN_WRAPPER(spell_mass_invis, SPELL_MASS_INVIS)
SHAMAN_WRAPPER(spell_dark_shroud, SPELL_DARK_SHROUD)
SHAMAN_WRAPPER(spell_blasphemy, SPELL_BLASPHEMY)
SHAMAN_WRAPPER(spell_hysteria, SPELL_HYSTERIA)
SHAMAN_WRAPPER(spell_banes, SPELL_BANES)
SHAMAN_WRAPPER(spell_conversion, SPELL_CONVERSION)
