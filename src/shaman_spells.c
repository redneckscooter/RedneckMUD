/*
 * Functional Shaman spell effects. These are balanced equivalents built
 * from the existing damage, healing, affect, and recall systems.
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
  new_affect(&af);
  af.spell = spellnum;
  af.location = location;
  af.modifier = modifier;
  af.duration = duration;
  affect_join(victim, &af, TRUE, FALSE, TRUE, FALSE);
}

static void shaman_affect_flag(struct char_data *victim, int spellnum, int flag, int duration)
{
  struct affected_type af;
  new_affect(&af);
  af.spell = spellnum;
  af.duration = duration;
  SET_BIT_AR(af.bitvector, flag);
  affect_join(victim, &af, TRUE, FALSE, TRUE, FALSE);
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
  case SPELL_PHANTOM_GRASP: case SPELL_DEMONIC_PUSH:
  case SPELL_FLAY_HEALTH: case SPELL_BLASPHEMY:
  case SPELL_HYSTERIA: case SPELL_BANES:
    dam = dice(5, 4) + level; hostile = TRUE; break;
  case SPELL_HEX: case SPELL_DETERIORATE: case SPELL_ENFEEBLEMENT:
  case SPELL_INSOMNIA: case SPELL_HEADSHRINKING: case SPELL_STIGMATIZE:
  case SPELL_WEAKEN: case SPELL_FAERIE_FIRE: case SPELL_FAERIE_FOG:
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
    send_to_char(victim, "A shimmering spirit-mark clings to you.\r\n");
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
    send_to_char(victim, "A protective force surrounds you.\r\n");
    break;
  case SPELL_DEMONIC_VISAGE: case SPELL_DARK_SHROUD:
    shaman_affect(victim, spellnum, APPLY_AC, -20, duration + 3);
    send_to_char(victim, "A dreadful shadowy visage shields you.\r\n");
    break;
  case SPELL_WEAPON_FREEING: case SPELL_FRENZY: case SPELL_WARCRY:
    shaman_affect(victim, spellnum, APPLY_HITROLL, 2, duration);
    shaman_affect(victim, spellnum, APPLY_DAMROLL, 2, duration);
    send_to_char(victim, "A battle-fury surges through your body.\r\n");
    break;
  case SPELL_LESSER_BOON:
    shaman_affect(victim, spellnum, APPLY_HITROLL, 1, duration);
    shaman_affect(victim, spellnum, APPLY_DAMROLL, 1, duration);
    send_to_char(victim, "A modest ancestral boon strengthens you.\r\n");
    break;
  case SPELL_FAST_HEALING: case SPELL_TRANCE:
    shaman_affect(victim, spellnum, APPLY_SAVING_SPELL, -1, duration);
    break;
  case SPELL_PHANTOM_GRASP: case SPELL_DEMONIC_PUSH:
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
  case SPELL_MASS_INVIS: {
    struct char_data *member;
    for (member = world[IN_ROOM(ch)].people; member; member = member->next_in_room)
      if (member == ch || (GROUP(ch) && GROUP(member) == GROUP(ch)))
        shaman_affect_flag(member, spellnum, AFF_INVISIBLE, duration);
    break;
  }
  case SPELL_ETHEREAL_PASSAGE:
    spell_recall(level, ch, victim, NULL);
    break;
  case SPELL_CONVERSION:
    GET_MANA(ch) = MIN(GET_MAX_MANA(ch), GET_MANA(ch) + level * 2);
    break;
  case SPELL_HEADSHRINKING:
    shaman_affect(victim, spellnum, APPLY_CON, -1, duration);
    break;
  default:
    break;
  }
}

void spell_cause_continual(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_CAUSE_CONTINUAL); }

void spell_cause_serious(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_CAUSE_SERIOUS); }

void spell_faerie_fire(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_FAERIE_FIRE); }

void spell_stigmatize(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_STIGMATIZE); }

void spell_fast_healing(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_FAST_HEALING); }

void spell_cause_critical(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_CAUSE_CRITICAL); }

void spell_weaken(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_WEAKEN); }

void spell_protection(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_PROTECTION); }

void spell_cure_serious(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_CURE_SERIOUS); }

void spell_plague(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_PLAGUE); }

void spell_weapon_freeing(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_WEAPON_FREEING); }

void spell_protective_shield(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_PROTECTIVE_SHIELD); }

void spell_demonic_visage(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_DEMONIC_VISAGE); }

void spell_faerie_fog(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_FAERIE_FOG); }

void spell_hex(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_HEX); }

void spell_dispel_magic(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_DISPEL_MAGIC); }

void spell_frenzy(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_FRENZY); }

void spell_trance(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_TRANCE); }

void spell_warcry(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_WARCRY); }

void spell_enfeeblement(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_ENFEEBLEMENT); }

void spell_phantom_grasp(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_PHANTOM_GRASP); }

void spell_cure_disease(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_CURE_DISEASE); }

void spell_headshrinking(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_HEADSHRINKING); }

void spell_lesser_boon(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_LESSER_BOON); }

void spell_deteriorate(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_DETERIORATE); }

void spell_demonic_push(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_DEMONIC_PUSH); }

void spell_ethereal_passage(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_ETHEREAL_PASSAGE); }

void spell_insomnia(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_INSOMNIA); }

void spell_flay_health(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_FLAY_HEALTH); }

void spell_dysentery(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_DYSENTERY); }

void spell_mass_invis(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_MASS_INVIS); }

void spell_dark_shroud(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_DARK_SHROUD); }

void spell_blasphemy(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_BLASPHEMY); }

void spell_hysteria(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_HYSTERIA); }

void spell_banes(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_BANES); }

void spell_conversion(int level, struct char_data *ch, struct char_data *victim, struct obj_data *obj)
{ (void)obj; shaman_spell(level, ch, victim, SPELL_CONVERSION); }
