/**************************************************************************
 * Shaman companions and command support.
 **************************************************************************/
#include "conf.h"
#include "sysdep.h"
#include "structs.h"
#include "utils.h"
#include "comm.h"
#include "db.h"
#include "handler.h"
#include "interpreter.h"
#include "act.h"
#include "fight.h"
#include "spells.h"

#define SHAMAN_MOB_WOLF       65000
#define SHAMAN_MOB_RAVEN      65001
#define SHAMAN_MOB_EARTH      65002
#define SHAMAN_MOB_FIRE       65003
#define SHAMAN_MOB_WATER      65004
#define SHAMAN_MOB_ANCESTOR   65005

#define SHAMAN_PET_PASSIVE    0
#define SHAMAN_PET_ASSIST     1
#define SHAMAN_PET_AGGRESSIVE 2

#define SHAMAN_TYPE_WOLF      0
#define SHAMAN_TYPE_RAVEN     1
#define SHAMAN_TYPE_EARTH     2
#define SHAMAN_TYPE_FIRE      3
#define SHAMAN_TYPE_WATER     4
#define SHAMAN_TYPE_ANCESTOR  5

struct shaman_pet_def {
  const char *name;
  mob_vnum vnum;
  int min_level;
  int hp_factor;
  int damage_dice;
  int damage_size;
  int hitroll_factor;
  int damroll_factor;
  byte type;
};

static const struct shaman_pet_def shaman_pets[] = {
  { "wolf",     SHAMAN_MOB_WOLF,     1,  9, 2, 4, 2, 2, SHAMAN_TYPE_WOLF },
  { "raven",    SHAMAN_MOB_RAVEN,    5,  6, 1, 5, 3, 1, SHAMAN_TYPE_RAVEN },
  { "earth",    SHAMAN_MOB_EARTH,   10, 15, 2, 3, 1, 1, SHAMAN_TYPE_EARTH },
  { "fire",     SHAMAN_MOB_FIRE,    15,  8, 3, 5, 2, 3, SHAMAN_TYPE_FIRE },
  { "water",    SHAMAN_MOB_WATER,   20, 10, 2, 4, 2, 1, SHAMAN_TYPE_WATER },
  { "ancestor", SHAMAN_MOB_ANCESTOR,25, 12, 3, 6, 3, 3, SHAMAN_TYPE_ANCESTOR }
};

static const struct shaman_pet_def *find_shaman_pet(const char *name)
{
  size_t i;
  for (i = 0; i < sizeof(shaman_pets) / sizeof(shaman_pets[0]); i++)
    if (is_abbrev(name, shaman_pets[i].name))
      return &shaman_pets[i];
  return NULL;
}

static bool is_shaman_pet(const struct char_data *mob)
{
  return mob && IS_NPC(mob) && mob->mob_specials.is_shaman_summon;
}

static int count_shaman_pets(struct char_data *owner)
{
  struct follow_type *f;
  int count = 0;
  for (f = owner->followers; f; f = f->next)
    if (is_shaman_pet(f->follower))
      count++;
  return count;
}

ACMD(do_summon)
{
  char arg[MAX_INPUT_LENGTH];
  const struct shaman_pet_def *pet;
  struct char_data *mob;
  int level, hp;

  one_argument(argument, arg);
  if (!IS_SHAMAN(ch)) {
    send_to_char(ch, "Only a Shaman can call upon the spirit companions.\r\n");
    return;
  }
  if (!*arg || !(pet = find_shaman_pet(arg))) {
    send_to_char(ch, "Summon which spirit? Wolf, Raven, Earth, Fire, Water, or Ancestor.\r\n");
    return;
  }
  if (GET_LEVEL(ch) < pet->min_level) {
    send_to_char(ch, "You are not experienced enough to summon that spirit.\r\n");
    return;
  }
  if (AFF_FLAGGED(ch, AFF_CHARM)) {
    send_to_char(ch, "You cannot command the spirit world while charmed.\r\n");
    return;
  }
  if (count_shaman_pets(ch) >= 1) {
    send_to_char(ch, "You may maintain only one summoned companion at a time. Dismiss your current companion first.\r\n");
    return;
  }
  if (!(mob = read_mobile(pet->vnum, VIRTUAL))) {
    log("SYSERR: Shaman summon mobile %d is missing.", pet->vnum);
    send_to_char(ch, "The spirit cannot find its way into this world.\r\n");
    return;
  }

  level = GET_LEVEL(ch);
  hp = MAX(10, level * pet->hp_factor);
  GET_LEVEL(mob) = level;
  GET_MAX_HIT(mob) = hp;
  GET_HIT(mob) = hp;
  GET_AC(mob) = MAX(-100, 100 - (level * 4));
  GET_HITROLL(mob) = level * pet->hitroll_factor / 10;
  GET_DAMROLL(mob) = level * pet->damroll_factor / 10;
  mob->mob_specials.damnodice = (byte)MAX(1, MIN(10, pet->damage_dice + level / 12));
  mob->mob_specials.damsizedice = (byte)MAX(2, MIN(12, pet->damage_size + level / 10));
  GET_POS(mob) = POS_STANDING;
  GET_DEFAULT_POS(mob) = POS_STANDING;
  mob->mob_specials.is_shaman_summon = TRUE;
  mob->mob_specials.shaman_pet_mode = SHAMAN_PET_ASSIST;
  mob->mob_specials.shaman_pet_type = pet->type;

  char_to_room(mob, IN_ROOM(ch));
  SET_BIT_AR(AFF_FLAGS(mob), AFF_CHARM);
  add_follower(mob, ch);
  act("$n calls forth $N from the spirit world.", TRUE, ch, 0, mob, TO_ROOM);
  send_to_char(ch, "You summon %s to serve as your companion.\r\n", GET_NAME(mob));
}

ACMD(do_petmode)
{
  char arg[MAX_INPUT_LENGTH];
  struct follow_type *f;
  byte mode;

  one_argument(argument, arg);
  if (!IS_SHAMAN(ch)) {
    send_to_char(ch, "Only a Shaman may set a spirit companion's combat mode.\r\n");
    return;
  }
  if (!*arg) {
    send_to_char(ch, "Set petmode to aggressive, assist, or passive.\r\n");
    return;
  }
  if (is_abbrev(arg, "aggressive"))
    mode = SHAMAN_PET_AGGRESSIVE;
  else if (is_abbrev(arg, "assist"))
    mode = SHAMAN_PET_ASSIST;
  else if (is_abbrev(arg, "passive"))
    mode = SHAMAN_PET_PASSIVE;
  else {
    send_to_char(ch, "Valid modes are aggressive, assist, and passive.\r\n");
    return;
  }

  for (f = ch->followers; f; f = f->next)
    if (is_shaman_pet(f->follower))
      f->follower->mob_specials.shaman_pet_mode = mode;

  if (!count_shaman_pets(ch))
    send_to_char(ch, "You have no summoned companion.\r\n");
  else
    send_to_char(ch, "Your companion's combat mode is now %s.\r\n", arg);
}

ACMD(do_petscout)
{
  if (!IS_NPC(ch) || !ch->mob_specials.is_shaman_summon ||
      ch->mob_specials.shaman_pet_type != SHAMAN_TYPE_RAVEN || !ch->master) {
    send_to_char(ch, "Only your spirit raven can scout for you.\r\n");
    return;
  }
  send_to_char(ch->master, "Your spirit raven scouts the nearby passages...\r\n");
  do_scan(ch->master, "", 0, 0);
}

ACMD(do_petstay)
{
  if (!IS_NPC(ch) || !ch->mob_specials.is_shaman_summon || !ch->master) {
    send_to_char(ch, "Only a summoned spirit can obey that order.\r\n");
    return;
  }
  ch->mob_specials.shaman_pet_stay = TRUE;
  act("$n settles in place and waits for its Shaman.", TRUE, ch, 0, 0, TO_ROOM);
}

ACMD(do_dismiss)
{
  char arg[MAX_INPUT_LENGTH];
  struct follow_type *f, *next;
  int dismissed = 0;

  one_argument(argument, arg);
  if (!IS_SHAMAN(ch)) {
    send_to_char(ch, "Only a Shaman may dismiss summoned spirit companions.\r\n");
    return;
  }
  if (*arg && !is_abbrev(arg, "followers") && !is_abbrev(arg, "all")) {
    send_to_char(ch, "Use 'dismiss followers' to dismiss your summoned companion.\r\n");
    return;
  }

  for (f = ch->followers; f; f = next) {
    struct char_data *pet = f->follower;
    next = f->next;
    if (!is_shaman_pet(pet))
      continue;
    stop_follower(pet);
    act("$n fades away into the spirit world.", TRUE, pet, 0, 0, TO_ROOM);
    extract_char(pet);
    dismissed++;
  }
  send_to_char(ch, dismissed ? "Your spirit companion%s return%s to the spirit world.\r\n"
                              : "You have no summoned companions.\r\n",
               dismissed == 1 ? "" : "s", dismissed == 1 ? "s" : "");
}

void shaman_cleanup_owner(struct char_data *owner)
{
  struct follow_type *f;
  if (!owner || IS_NPC(owner))
    return;
  for (f = owner->followers; f; f = f->next)
    if (is_shaman_pet(f->follower))
      extract_char(f->follower);
}

/* Called during the owner's combat round. Only aggressive companions join
 * automatically; assist-mode companions still respond to the normal order. */
void shaman_auto_assist(struct char_data *owner)
{
  struct follow_type *f;
  if (!owner || IS_NPC(owner) || !IS_SHAMAN(owner) || !FIGHTING(owner))
    return;

  for (f = owner->followers; f; f = f->next) {
    struct char_data *pet = f->follower;
    if (!is_shaman_pet(pet) || IN_ROOM(pet) != IN_ROOM(owner) || DEAD(pet))
      continue;
    if (pet->mob_specials.shaman_pet_type == SHAMAN_TYPE_WATER &&
        GET_HIT(owner) < GET_MAX_HIT(owner)) {
      int healing = MAX(1, GET_LEVEL(owner) / 5);
      GET_HIT(owner) = MIN(GET_MAX_HIT(owner), GET_HIT(owner) + healing);
    }
    if (pet->mob_specials.shaman_pet_mode != SHAMAN_PET_AGGRESSIVE ||
        FIGHTING(pet) || GET_POS(pet) != POS_STANDING)
      continue;
    do_assist(pet, GET_NAME(owner), 0, 0);
  }
}

/* Shaman utility skills. */
ACMD(do_meditate)
{
  int gain;
  if (!IS_SHAMAN(ch) || IS_NPC(ch) || GET_SKILL(ch, SKILL_MEDITATION) <= 0) {
    send_to_char(ch, "You have not learned the art of shamanic meditation.\r\n");
    return;
  }
  if (GET_POS(ch) == POS_FIGHTING || FIGHTING(ch)) {
    send_to_char(ch, "You cannot meditate while fighting.\r\n");
    return;
  }
  if (GET_MANA(ch) >= GET_MAX_MANA(ch)) {
    send_to_char(ch, "Your spirit is already fully rested.\r\n");
    return;
  }
  if (rand_number(1, 100) > GET_SKILL(ch, SKILL_MEDITATION)) {
    send_to_char(ch, "You cannot quiet your thoughts enough to meditate.\r\n");
    WAIT_STATE(ch, PULSE_VIOLENCE);
    return;
  }
  gain = 4 + GET_LEVEL(ch) / 3;
  GET_MANA(ch) = MIN(GET_MAX_MANA(ch), GET_MANA(ch) + gain);
  send_to_char(ch, "You settle into meditation and restore %d mana.\r\n", gain);
  WAIT_STATE(ch, PULSE_VIOLENCE * 2);
}

ACMD(do_lore)
{
  char arg[MAX_INPUT_LENGTH];
  struct obj_data *obj;
  one_argument(argument, arg);
  if (!IS_SHAMAN(ch) || IS_NPC(ch) || GET_SKILL(ch, SKILL_LORE) <= 0) {
    send_to_char(ch, "You have not learned the Shaman's lore.\r\n");
    return;
  }
  if (!*arg) {
    send_to_char(ch, "Lore what item?\r\n");
    return;
  }
  if (!(obj = get_obj_vis(ch, arg, NULL))) {
    send_to_char(ch, "You cannot identify that item.\r\n");
    return;
  }
  spell_identify(GET_LEVEL(ch), ch, ch, obj);
  WAIT_STATE(ch, PULSE_VIOLENCE);
}
