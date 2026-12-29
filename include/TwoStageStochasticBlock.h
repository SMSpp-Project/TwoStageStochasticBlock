/*--------------------------------------------------------------------------*/
/*------------------ File TwoStageStochasticBlock.h ------------------------*/
/*--------------------------------------------------------------------------*/
/** @file
 * Header file of TwoStageStochasticBlock, a class for representing a two-stage
 * stochastic programming problem.
 *
 * \author Antonio Frangioni \n
 *         Dipartimento di Informatica \n
 *         Universita' di Pisa \n
 *
 * \author Donato Meoli \n
 *         Dipartimento di Informatica \n
 *         Universita' di Pisa \n
 *
 * \copyright &copy; by Antonio Frangioni and Donato Meoli
 */
/*--------------------------------------------------------------------------*/
/*----------------------------- DEFINITIONS --------------------------------*/
/*--------------------------------------------------------------------------*/

#ifndef __TwoStageStochasticBlock
#define __TwoStageStochasticBlock
                      /* self-identification: #endif at the end of the file */

/*--------------------------------------------------------------------------*/
/*------------------------------ INCLUDES ----------------------------------*/
/*--------------------------------------------------------------------------*/

#include "Block.h"

#include "Solution.h"

#include "StochasticBlock.h"

#include "ScenarioGenerator.h"

#include "DiscreteScenarioSet.h"

#include <memory>

#include <tuple>

/*--------------------------------------------------------------------------*/
/*----------------------------- NAMESPACE ----------------------------------*/
/*--------------------------------------------------------------------------*/

/// namespace for the Structured Modeling System++ (SMS++)
namespace SMSpp_di_unipi_it {

 class AbstractBlock;   // forward definition of AbstractBlock

 class LinearFunction;  // forward definition of LinearFunction

/*--------------------------------------------------------------------------*/
/*------------------- CLASS TwoStageStochasticBlock ------------------------*/
/*--------------------------------------------------------------------------*/
/*--------------------------- GENERAL NOTES --------------------------------*/
/*--------------------------------------------------------------------------*/
/// TwoStageStochasticBlock, representing a two-stage stochastic problem
/** The TwoStageStochasticBlock is a class that derives from Block and
 * represents a two-stage stochastic programming problem.
 *
 * The problem is the two-stage stochastic program
 * \f[
 *   \min \Bigl\{ \, c^\top x + \sum_{s=0}^{S-1} p_s Q( x , \xi_s ) \, : \,
 *                x \in X \, \Bigr\} \,, \qquad
 *   Q( x , \xi ) = \min \{ \, q( \xi )^\top y \, : \,
 *                          W( \xi ) y = h( \xi ) - T( \xi ) x \,, \;
 *                          y \ge 0 \, \}
 * \f]
 * of [Birge and Louveaux, "Introduction to Stochastic Programming",
 * Springer, 2nd ed. (2011)], with \f$ S \f$ scenarios \f$ \xi_s \f$ of
 * probabilities \f$ p_s \f$ and the inner Block as the problem of one
 * scenario (linear here for clarity; the inner Block may be any Block), and
 * its extensive (deterministic equivalent) form is
 * \f[
 *   \min \Bigl\{ \, \sum_{s=0}^{S-1} p_s \bigl( c^\top x^s +
 *                q( \xi_s )^\top y^s \bigr) \, : \,
 *                ( x^s , y^s ) \in F( \xi_s ) \,, \;
 *                x^0 = x^s \,, \; s = 1 , \dots , S - 1 \, \Bigr\} \,,
 * \f]
 * where \f$ F( \xi_s ) \f$ is the feasible set of the copy of scenario
 * \f$ s \f$, \f$ x^s \f$ its copy of the here-and-now (first-stage)
 * Variable, and the last constraints are the non-anticipativity ones
 * [see generate_abstract_constraints()].
 *
 * This class builds the extensive form of a two-stage stochastic problem by:
 * - Creating N copies of the inner deterministic Block (one per scenario)
 * - Adding non-anticipativity constraints to ensure first-stage variables
 *   are the same across all scenarios,
 * - Giving the Objective of each copy the probability of its scenario as its
 *   weight [see Block::set_objective_weight()], times the weight it has of
 *   its own, which every Solver of the TwoStageStochasticBlock applies.
 *
 * The class uses serialization/deserialization to create copies of the inner
 * Block, which works for all Block types without requiring them to implement
 * any special copy methods. The inner Block is serialized once and then
 * deserialized N times to create independent copies for each scenario.
 *
 * Scenario data is applied automatically when a ScenarioGenerator is provided,
 * either through deserialization (when a ScenarioSet is present in the netCDF)
 * or by explicitly setting one via set_scenario_generator(). The class uses
 * the StochasticBlock as a temporary "applicator" for scenarios: it sets each
 * block copy as the inner block of StochasticBlock, applies the scenario data
 * through StochasticBlock's set_data() method (which uses the DataMappings),
 * then restores the original inner block. This approach eliminates the need
 * for DataMapping::set_caller() and provides a cleaner architecture.
 */

 class TwoStageStochasticBlock : public Block {

/*--------------------------------------------------------------------------*/
/*----------------------- PUBLIC PART OF THE CLASS -------------------------*/
/*--------------------------------------------------------------------------*/

 public:

 /// the Solution reads and writes the duals of the here-and-now constraints
 friend class TwoStageStochasticBlockSolution;

/*--------------------------------------------------------------------------*/
/*--------- CONSTRUCTING AND DESTRUCTING TwoStageStochasticBlock -----------*/
/*--------------------------------------------------------------------------*/
 /** @name Constructing and destructing TwoStageStochasticBlock
  *  @{ */

 /// constructor
 /** Constructs a TwoStageStochasticBlock with the given \p father Block.
  * The input parameter has a default value (\c nullptr), so that this can be
  * used as the void constructor.
  *
  * @param father A pointer to the father Block of this
  *               TwoStageStochasticBlock.
  */
 explicit TwoStageStochasticBlock( Block * father = nullptr )
  : Block( father ) {}

/*--------------------------------------------------------------------------*/

 /// constructor with ScenarioGenerator
 /** Constructs a TwoStageStochasticBlock with the given \p father Block and
  * \p generator ScenarioGenerator. When a generator is provided, scenarios
  * will be automatically applied to block copies during creation.
  * The TwoStageStochasticBlock takes ownership of the generator and will
  * delete it in the destructor.
  *
  * @param father A pointer to the father Block of this
  *               TwoStageStochasticBlock.
  *
  * @param generator A pointer to the ScenarioGenerator for automatic scenario
  *                  application.
  */
 TwoStageStochasticBlock( Block * father , ScenarioGenerator * generator )
  : Block( father ) , scenario_generator( generator ) {}

/*--------------------------------------------------------------------------*/

 /// destructor of TwoStageStochasticBlock

 virtual ~TwoStageStochasticBlock() override;

/*--------------------------------------------------------------------------*/
 /// generate the static variables of the TwoStageStochasticBlock
 /** This method generates the abstract variables by calling
  * generate_abstract_variables() on all sub-blocks (scenario blocks). The
  * TwoStageStochasticBlock itself doesn't create any variables - all
  * variables exist within the scenario blocks.
  *
  * @param stvv Configuration for variable generation (passed to sub-blocks)
  */

 void generate_abstract_variables( Configuration * stvv = nullptr ) override;

/*--------------------------------------------------------------------------*/
 /// generate the static constraint of the TwoStageStochasticBlock
 /** This method generates the non-anticipativity constraints, which tie
  * the here-and-now Variable of the scenarios, in one of two forms chosen
  * by stcc, a SimpleConfiguration< int > (if stcc is nullptr, by the
  * f_static_constraints_Configuration of the BlockConfig, if any):
  *
  * - 0 (the default): anchor, \f$x^0 = x^s\f$ for \f$s = 1, \dots, S - 1\f$;
  *
  * - 1: sequential, \f$x^{s-1} = x^s\f$ for \f$s = 1, \dots, S - 1\f$.
  *
  * Only bit 0 of the value chooses the form; bit 1 (value 2) declares the
  * recourse monotone, which changes the coupling of the Benders form [see
  * get_Benders_form()] and not these constraints. The two forms define the
  * same set and the same Lagrangian bound, but the dual of the anchor one
  * is better conditioned, by the following argument of ours (no source):
  * the rows of the anchor form are \f$ e_0 - e_s \f$, those of the
  * sequential one \f$ e_{s-1} - e_s \f$, and the Gram matrix
  * \f$ A A^\top \f$ of the \f$ S - 1 \f$ rows, on which the conditioning of
  * the dual problem depends, is \f$ I + \mathbf{1} \mathbf{1}^\top \f$ for
  * the anchor form, with eigenvalues 1 and \f$ S \f$, and the tridiagonal
  * \f$ \mathrm{tridiag}( -1 , 2 , -1 ) \f$ for the sequential one, with
  * eigenvalues \f$ 2 - 2 \cos( k \pi / S ) \f$, \f$ k = 1 , \dots , S - 1
  * \f$; the condition number is then \f$ S \f$ for the anchor form and
  * about \f$ 4 S^2 / \pi^2 \f$ for the sequential one. */

 void generate_abstract_constraints( Configuration * stcc = nullptr ) override;

/*--------------------------------------------------------------------------*/
 /// generate the objective of the TwoStageStochasticBlock
 /** Generates the objective function for the two-stage stochastic block.
  *
  * This method generates the objectives of all the scenario blocks, whose
  * probability is the weight of their Objective [see deserialize()], and
  * then calls the base class method. If no ScenarioGenerator is available,
  * the scenarios have no probability and their objectives are summed.
  *
  * @param objc optional Configuration for objective generation
  */
 void generate_objective( Configuration * objc = nullptr ) override;

/*--------------------------------------------------------------------------*/
 /// loads TwoStageStochasticBlock out of an istream - not implemented yet

 void load( std::istream & input , char frmt = 0 ) override {
  throw(std::logic_error(
   "TwoStageStochasticBlock::load: method not implemented yet." ) );
 }

/*--------------------------------------------------------------------------*/
 /// de-serialize a TwoStageStochasticBlock out of netCDF::NcGroup
 /** The method takes a netCDF::NcGroup supposedly containing all the
  * information required to de-serialize the TwoStageStochasticBlock. Besides
  * the mandatory "type" attribute of any :Block, the group must contain the
  * following:
  *
  * - NumberScenarios: dimension specifying the number of scenarios
  * - StochasticBlock: group containing the StochasticBlock definition
  * - StaticAbstractPath (optional): group with AbstractPaths to first-stage
  *   variables. Without it this Block has no first-stage variable of its
  *   own, which is the case when the first-stage decision is stated above
  *   it, in a Block of its own, rather than replicated in each scenario
  * - DynamicAbstractPath (optional): currently not supported
  *
  * This method creates N copies of the inner block (one per scenario) by
  * deserializing directly from the Block group in the netCDF data. This
  * avoids the need for temporary files and creates independent copies
  * efficiently.
  *
  * If a ScenarioGenerator group is present (e.g., DiscreteScenarioSet), it
  * will be automatically deserialized and used to apply scenario data to each
  * block copy. The probability of each scenario becomes the weight of the
  * Objective of its copy [see Block::set_objective_weight()] with no
  * Modification, since nobody listens to a Block being built.
  *
  * If anything throws (e.g., the deserialization of a copy fails), the
  * exception is propagated with every Block where the destructor deletes it
  * once: the original inner Block back into the StochasticBlock and each
  * copy either in the scenarios or already deleted.
  *
  * @param group A netCDF::NcGroup holding the data describing this
  *              TwoStageStochasticBlock.
  */

 void deserialize( const netCDF::NcGroup & group ) override {
  deserialize_dim( group , "NumberScenarios" , f_number_scenarios , false );

  // Get the StochasticBlock group which contains the inner Block definition
  auto StochasticBlock_group = group.getGroup( "StochasticBlock" );
  if( StochasticBlock_group.isNull() )
   throw(std::logic_error( "TwoStageStochasticBlock::deserialize: "
    "'StochasticBlock' not found." ) );

  // Get the Block group that contains the inner block definition
  auto Block_group = StochasticBlock_group.getGroup( "Block" );
  if( Block_group.isNull() )
   throw(std::logic_error( "TwoStageStochasticBlock::deserialize: "
    "'Block' sub-group not found in 'StochasticBlock'." ) );

  // Deserialize the StochasticBlock (with DataMappings)
  // The new_Block function will handle all the deserialization including
  // inner block and DataMappings
  auto * sb = new_Block( StochasticBlock_group , this );
  stochastic_block = dynamic_cast< StochasticBlock * >(sb);

  if( ! stochastic_block ) {
   delete sb;
   throw( std::logic_error(
     "TwoStageStochasticBlock::deserialize: sub-Block is "
     "not a StochasticBlock." ) );
   }

  // Save the original inner block to restore later
  auto * original_inner_block = stochastic_block->get_inner_block();
  if( ! original_inner_block )
   throw( std::logic_error( "TwoStageStochasticBlock::deserialize: "
    "StochasticBlock has no inner block." ) );

  v_Block.reserve( f_number_scenarios );
  v_scenario_probability.clear();

  // Check for a ScenarioGenerator group (could be DiscreteScenarioSet or
  // other)
  auto DiscreteScenarioSet_group = group.getGroup( "DiscreteScenarioSet" );
  bool has_discrete_scenarios = ! DiscreteScenarioSet_group.isNull();

  if( has_discrete_scenarios ) {
   // Create and deserialize the DiscreteScenarioSet
   auto dss = std::make_unique< DiscreteScenarioSet >();
   dss->deserialize( DiscreteScenarioSet_group );
   scenario_generator = dss.release(); // Always owned

   // Initialize the scenario generator
   scenario_generator->init_representative_pool( f_number_scenarios );
  }

  // A scenario_generator may instead have been set externally (e.g. by an
  // enclosing MultiStageStochasticBlock handing this inner Block a view onto
  // its shared scenario tree). Then scenarios are injected from it all the
  // same; the only difference is no DiscreteScenarioSet was built/owned here.
  // Rewind it to the first scenario before the loop.
  bool has_scenarios = has_discrete_scenarios ||
                       ( scenario_generator != nullptr );
  if( has_scenarios && ( ! has_discrete_scenarios ) )
   scenario_generator->reset_pool();

  // Create blocks with scenarios applied using StochasticBlock as applicator;
  // whatever throws in between, the original inner block goes back into the
  // StochasticBlock and each copy is either in v_Block or deleted, so that
  // the destructor deletes every Block once
  try {
   for( Index i = 0; i < f_number_scenarios ; ++i ) {
    // Create a fresh copy of the inner block through deserialization
    std::unique_ptr< Block > block_copy( new_Block( Block_group , this ) );

    if( ! block_copy )
     throw( std::logic_error(
      "TwoStageStochasticBlock::deserialize: failed to create block copy "
      "through deserialization for scenario " +
      std::to_string( i ) ) );

    if( has_scenarios ) {
     // Apply scenario data from the generator (own DiscreteScenarioSet or an
     // externally-provided view onto a shared scenario tree)
     // 1. Set the copy as inner block of StochasticBlock (don't destroy
     //    previous)
     stochastic_block->set_inner_block( block_copy.get() , false );

     // 2. Update all DataMapping callers to point to the new block
     const auto & data_mappings = stochastic_block->get_data_mappings();
     for( auto & dm : data_mappings )
      dm->set_caller_from_reference( block_copy.get() );

     // 3. Apply the current scenario through StochasticBlock, keeping its
     //    probability [see get_leaf_probability()]
     v_scenario_probability.push_back(
                   scenario_generator->get_current_scenario_probability() );
     auto scenario_data = scenario_generator->get_current_scenario();
     // Convert span to vector for compatibility with set_data
     std::vector scenario_vec( scenario_data.begin() , scenario_data.end() );
     stochastic_block->set_data( scenario_vec );

     // Move to next scenario for next iteration
     if( i < f_number_scenarios - 1 )
      scenario_generator->next_scenario();
    }

    // Add the block to v_Block
    v_Block.push_back( block_copy.release() );
   }

   // the probability of each scenario is the weight of the Objective of its
   // copy [see Block::set_objective_weight()], times the one it has read;
   // the copies are being built and nobody listens to them, hence the weight
   // is set with no Modification, which a Block reading its own abstract
   // Modification would be asked to make sense of
   for( Index i = 0 ; i < v_scenario_probability.size() ; ++i )
    if( v_scenario_probability[ i ] != 1 )
     v_Block[ i ]->set_objective_weight( v_Block[ i ]->get_objective_weight()
                                         * v_scenario_probability[ i ] ,
                                         eNoMod );
   }
  catch( ... ) {
   stochastic_block->set_inner_block( original_inner_block , false );
   for( const auto & dm : stochastic_block->get_data_mappings() )
    dm->set_caller_from_reference( original_inner_block );
   for( auto * block_copy : v_Block )
    block_copy->set_f_Block( this );
   throw;
   }

  // Restore the original inner block, re-pointing the DataMapping callers
  // (which the scenario loop above left inside the last block copy) back
  // into it
  stochastic_block->set_inner_block( original_inner_block , false );
  for( const auto & dm : stochastic_block->get_data_mappings() )
   dm->set_caller_from_reference( original_inner_block );

  // the scenario copies are sub-Block of this Block, not of the
  // StochasticBlock: set_inner_block() re-pointed their father to it while it
  // was serving as the applicator of the scenario data, and nothing put it
  // back. Leaving it there makes the father chain and v_Block disagree, and
  // since anyone_there() descends along v_Block while Modification climb
  // along the fathers, the StochasticBlock sits in the latter with the flag
  // never set, and silently drops every Modification coming from a scenario
  for( auto * block_copy : v_Block )
   block_copy->set_f_Block( this );

  // AbstractPath(s) to map both here-and-now static and dynamic variables

  auto static_path_group = group.getGroup( "StaticAbstractPath" );

  // the group is optional: without it this Block has no here-and-now
  // Variable of its own, which is what the scenarios look like when the
  // first-stage decision is stated above them, in a Block of its own, rather
  // than replicated in each of them and tied by the non-anticipativity
  // Constraint. There is then nothing to address and nothing to tie
  if( ! static_path_group.isNull() )
   AbstractPath::vector_deserialize( static_path_group ,
                                     v_paths_to_static_vars );

  auto dynamic_path_group = group.getGroup( "DynamicAbstractPath" );

  if( ! dynamic_path_group.isNull() )
   throw(std::invalid_argument( "TwoStageStochasticBlock::deserialize: "
    "cannot handle dynamic here-and-now variables "
    "right now." ) );
  // AbstractPath::vector_deserialize( dynamic_path_group ,
  // v_paths_to_dynamic_vars );

  Block::deserialize( group );
 }

/*--------------------------------------------------------------------------*/
/*-------- METHODS FOR Saving THE DATA OF THE TwoStageStochasticBlock ------*/
/*--------------------------------------------------------------------------*/
 /** @name Saving the data of the TwoStageStochasticBlock
  *  @{ */

 void print( std::ostream & output , char vlvl = 0 ) const override;

/*--------------------------------------------------------------------------*/
 /// serialize a TwoStageStochasticBlock into a netCDF::NcGroup
 /** Serialize a TwoStageStochasticBlock into a netCDF::NcGroup with the format
  * explained in the comments of the deserialize() function.
  *
  * @param group The NcGroup in which this TwoStageStochasticBlock will be
  *              serialized.
  */

 void serialize( netCDF::NcGroup & group ) const override;

/*--------------------------------------------------------------------------*/
/*------ METHODS FOR READING THE DATA OF THE TwoStageStochasticBlock -------*/
/*--------------------------------------------------------------------------*/
 /** @name Reading the data of the TwoStageStochasticBlock
     @{ */

 /// returns a sub-Block of this TwoStageStochasticBlock
 /** This function returns the sub-Block at the given scenario index.
  * The scenario index must be between 0 and get_number_scenarios() - 1.
  * If the index is invalid, an exception is thrown.
  *
  * @param scenario The index of the scenario (0 to n_scenarios-1)
  *
  * @return The inner Block copy for the specified scenario
  */
 virtual Block *get_sub_Block( Index scenario ) const;

/*--------------------------------------------------------------------------*/

 /// returns the Block against which the here-and-now paths are resolved
 /** Returns the Block relative to which the here-and-now AbstractPath in
  * v_paths_to_static_vars are resolved for the given \p scenario. For a plain
  * TwoStageStochasticBlock this is the scenario sub-Block itself, i.e.,
  * get_sub_Block( scenario ). Derived classes that nest a further stochastic
  * structure (such as MultiStageStochasticBlock, whose sub-Blocks are
  * themselves TwoStageStochasticBlock) override this to descend into the
  * representative sub-Block where the here-and-now variables physically live,
  * so that the inherited constraint, Variable and Solution machinery keeps
  * working unchanged. */

 virtual Block * get_first_stage_block( Index scenario ) const {
  return( get_sub_Block( scenario ) );
  }

/*--------------------------------------------------------------------------*/

 /// returns the number of scenarios
 /** This function returns the number of scenarios. */
 Index get_number_scenarios( void ) const { return( f_number_scenarios ); }

/*--------------------------------------------------------------------------*/

 /// returns the number of leaves of the scenario structure
 /** Returns how many Block the uncertainty is finally realized in, which for
  * a plain TwoStageStochasticBlock is the number of scenarios. It differs
  * from get_number_scenarios() in a derived class nesting a further
  * stochastic structure, where each scenario carries a whole subtree: there
  * the leaves are those of all the subtrees together. Whoever has to act on
  * every realization, rather than on one representative per scenario, counts
  * them with this and reaches them with get_leaf_block(). */

 virtual Index get_number_leaves( void ) const {
  return( get_number_scenarios() );
  }

/*--------------------------------------------------------------------------*/

 /// returns the Block of the \p leaf -th realization
 /** Returns the Block the here-and-now AbstractPath are resolved against for
  * the \p leaf -th realization, with \p leaf in [ 0 , get_number_leaves() ).
  * For a plain TwoStageStochasticBlock this is get_first_stage_block( leaf );
  * a derived class nesting a further stochastic structure flattens its own
  * subtrees into a single index here, so that the leaves of the whole tree
  * are enumerated in order. */

 virtual Block * get_leaf_block( Index leaf ) const {
  return( get_first_stage_block( leaf ) );
  }

/*--------------------------------------------------------------------------*/

 /// returns the probability of the \p leaf -th realization
 /** Returns the probability of the scenario of the \p leaf -th realization
  * [see get_leaf_block()], or 1 if there is no ScenarioGenerator. The
  * probability is not written in the Objective of the leaf: it is the weight
  * of the Objective of the scenario [see Block::set_objective_weight()],
  * and the factor by which the Objective of the leaf enters this
  * TwoStageStochasticBlock is Block::get_objective_weight( this ) of the
  * Block of that Objective. For a plain TwoStageStochasticBlock the leaves
  * are the scenarios, and \p leaf is in [ 0 , get_number_leaves() ). */

 virtual double get_leaf_probability( Index leaf ) const {
  return( leaf < v_scenario_probability.size() ?
          v_scenario_probability[ leaf ] : 1.0 );
  }

/*--------------------------------------------------------------------------*/

 /// sets the ScenarioGenerator for automatic scenario application
 /** This method sets a ScenarioGenerator that will be used to automatically
  * apply scenario data to block copies. The generator must provide scenarios
  * compatible with the StochasticBlock's DataMappings.
  * The TwoStageStochasticBlock takes ownership of the generator and will
  * delete it in the destructor. If the scenarios are there already, the
  * probabilities of the generator become the weights of their Objective
  * [see Block::set_objective_weight()], in place of the ones they had, which
  * throws std::logic_error if a Solver is attached to them.
  *
  * @param generator Pointer to the ScenarioGenerator
  */
 void set_scenario_generator( ScenarioGenerator * generator );

/*--------------------------------------------------------------------------*/

 /// returns the first-stage (here-and-now) variables
 /** This function returns all first-stage variables from the first scenario.
  * These are the variables that must have the same value across all scenarios
  * due to non-anticipativity constraints. The method requires that abstract
  * variables have been generated first (by calling
  * generate_abstract_variables).
  *
  * @return A vector containing pointers to all first-stage ColVariable objects
  *         from scenario 0. Returns empty vector if variables haven't been
  *         generated yet or if there are no first-stage variables.
  *
  * @note The returned variables are from scenario 0, but due to
  * non-anticipativity constraints, they represent the same decisions across
  * all scenarios.
  */
 std::vector< ColVariable * > get_first_stage_variables( void ) const;

/*--------------------------------------------------------------------------*/

 /// returns the sense of the Objective of the TwoStageStochasticBlock
 /** This function returns the sense of the Objective of the
  * TwoStageStochasticBlock, which is defined to be the sense of the
  * Objective of its first inner Block. If this TwoStageStochasticBlock has
  * no inner Block, this function returns Objective::eUndef.
  *
  * @return the sense of the Objective of the first inner Block of this
  *         TwoStageStochasticBlock if there is one. Otherwise, it returns
  *         Objective::eUndef. */

 int get_objective_sense( void ) const override;

/*--------------------------------------------------------------------------*/
 /// return the paths to static here-and-now variables
 /** Returns a const reference to the vector of AbstractPaths that point to
  * the static (first-stage, here-and-now) variables in the scenario blocks.
  *
  * @return const reference to v_paths_to_static_vars
  */

 const std::vector< std::unique_ptr< AbstractPath > > &
                       get_paths_to_static_here_and_now_vars( void ) const {
  return( v_paths_to_static_vars );
  }

/*--------------------------------------------------------------------------*/
 /// return the paths to dynamic here-and-now variables
 /** Returns a const reference to the vector of AbstractPaths that point to
  * the dynamic (first-stage, here-and-now) variables in the scenario blocks.
  *
  * @return const reference to v_paths_to_dynamic_vars
  */

 const std::vector< std::unique_ptr< AbstractPath > > &
                       get_paths_to_dynamic_here_and_now_vars( void ) const {
  return( v_paths_to_dynamic_vars );
  }

/*--------------------------------------------------------------------------*/
 /// returns the Benders form of the two-stage problem
 /** Returns a new AbstractBlock that describes the same problem as this one
  * in the form a Benders decomposition (the L-shaped method of [Van Slyke
  * and Wets, SIAM J. Appl. Math. 17(4) (1969), 638-663]) asks for: its
  * static Variable are a
  * single copy of the static here-and-now Variable (with the integrality of
  * those of the first leaf and, as the only Constraint, their box, i.e., the
  * intersection of the bounds of the Variable with those the leaf states as
  * OneVarConstraint), its Objective is the cost of the design, and it has
  * one sub-Block per leaf, which holds the leaf and the coupling
  * \f[
  *   x^\ell_j - x_j = 0 \qquad j = 1 , \ldots , n
  * \f]
  * written as dynamic FRowConstraint, or x^\ell_j - x_j <= 0 if bit 1 of
  * the f_static_constraints_Configuration of the BlockConfig (a
  * SimpleConfiguration< int >) declares the recourse monotone [see
  * generate_abstract_constraints()]; since SMS++ 0.9.0 the equality is the
  * default, the inequality being always used before. The cost of the
  * design is taken out of the Objective of every leaf, where it is a term
  * of a LinearFunction, and summed into that of the root, which pays it
  * once; with the inequality, the value of a sub-Block can then only
  * decrease as x grows, hence its Benders cuts never increase in x. The
  * sub-Block carries the weight of the ancestors of its leaf below this
  * Block [see Block::get_objective_weight()], which the leaf, once moved,
  * would lose.
  *
  * The form with the inequality is the problem only under the hypothesis of
  * *monotone recourse*: in every leaf, raising the here-and-now Variable
  * from x to x' >= x never increases the value of the rest of the leaf,
  * i.e., a capacity that is not used costs nothing there. The coupling
  * lets the copy x^\ell stay below x, hence the value of a sub-Block is the
  * least value of its leaf over all the x^\ell <= x, and when the hypothesis
  * does not hold (e.g., the Variable is a commitment whose imbalance is
  * paid both ways, or the leaf has rows that bound x^\ell from below) the
  * form is a relaxation of the problem, and its optimal value a lower bound
  * on that of this Block, not the value itself. The hypothesis is not
  * checked.
  *
  * The leaves are moved into the returned AbstractBlock rather than copied,
  * hence this TwoStageStochasticBlock cannot be used until
  * give_back_Benders_form() has been called; the abstract representation
  * has to have been generated before. Returns nullptr, having touched
  * nothing, if there are no static here-and-now Variable or the leaves do
  * not all have the same number of them. */

 virtual AbstractBlock * get_Benders_form( void );

/*--------------------------------------------------------------------------*/
 /// gives back what get_Benders_form() has taken, and deletes the form
 /** Puts each leaf back under its original father, writes the cost of the
  * design back into the Objective of every leaf, and deletes \p form, which
  * must be the one returned by the last call to get_Benders_form() and must
  * have no Solver attached any longer. The Variable of the leaves keep the
  * values the solution of the form has left in them. */

 virtual void give_back_Benders_form( AbstractBlock * form );

/*--------------------------------------------------------------------------*/
/*----------------------- Methods for handling Solution --------------------*/
/*--------------------------------------------------------------------------*/
 /// returns a TwoStageStochasticBlockSolution with the current solution
 /** Returns a TwoStageStochasticBlockSolution representing the current
  * solution status of this TwoStageStochasticBlock. What kind of solution
  * is saved depends on the integer value ws, obtained as follows:
  *
  * - if solc != nullptr and it is a SimpleConfiguration< int >, then
  *   ws == solc->f_value:
  *
  * - if solc == nullptr, f_BlockConfig != nullptr,
  *   f_BlockConfig->f_solution_Configuration != nullptr and it
  *   is a SimpleConfiguration< int >, ws is its f_value
  *
  * - if solc == nullptr, f_BlockConfig != nullptr,
  *   f_BlockConfig->f_solution_Configuration != nullptr and it
  *   is a SimpleConfiguration< std::pair< int , Configuration * >, ws is
  *   its f_value->first
  *
  * - otherwise ws is 3 (save here-and-now variables and and the individual
  *   scenarios Solution)
  *
  * The encoding of ws is bit-wise:
  *
  *   = bit 0 (& 1): means "save the here-and-now variables"
  *
  *   = bit 1 (& 2): means "save the individual scenarios Solution"
  *
  *   = bit 2 (& 4): means "save the dual variables of the non-anticipativity
  *                  constraints"
  *
  * If a SimpleConfiguration< int > is used, then all the subsequent bits
  * are passed as a the int value in a SimpleConfiguration< int > that is
  * passed as Configuration to get_Solution() when it is called to read() the
  * Solution of the individual scenario; if such values are 0, no
  * Configuration is passed (the default is used). If a
  * SimpleConfiguration< std::pair< int , Configuration * > is used, then its
  * f_value->second is passed to the inner get_Solution() instead. The
  * Solution keeps a copy of its own of either [see set_inner_Config()], so
  * solc stays of the caller.
  *
  * Note that, although the method clearly returns a
  * TwoStageStochasticBlockSolution, formally the return type is Solution *.
  * This is because it is not possible to forward declare
  * TwoStageStochasticBlockSolution as a derived class from Solution, nor to
  * define TwoStageStochasticBlockSolution before TwoStageStochasticBlock
  * because the former uses some type information declared in the latter. */

 Solution * get_Solution( Configuration * solc = nullptr ,
                          bool emptys = false ) override;

/** @} ---------------------------------------------------------------------*/
/*--------------------------------------------------------------------------*/
/*--------------------- PROTECTED PART OF THE CLASS ------------------------*/
/*--------------------------------------------------------------------------*/

 protected:

/*--------------------------------------------------------------------------*/
/*-------------------------- PROTECTED METHODS -----------------------------*/
/*--------------------------------------------------------------------------*/

 /// states that the Variable have been generated
 void set_variables_generated( void ) { AR |= HasVar; }

 /// states that the Constraint have been generated
 void set_constraints_generated( void ) { AR |= HasCst; }

 /// states that the Objective has been generated
 void set_objective_generated( void ) { AR |= HasObj; }

 /// indicates whether the Variable have been generated
 bool variables_generated( void ) const { return( AR & HasVar ); }

 /// indicates whether the Constraint have been generated
 bool constraints_generated( void ) const { return( AR & HasCst ); }

 /// indicates whether the Objective has been generated
 bool objective_generated( void ) const { return( AR & HasObj ); }

/*--------------------------------------------------------------------------*/
/*---------------------------- PROTECTED FIELDS  ---------------------------*/
/*--------------------------------------------------------------------------*/

/*---------------------------------- data ----------------------------------*/

 Index f_number_scenarios{};
 ///< The number of scenarios

 StochasticBlock * stochastic_block = nullptr;
 ///< The StochasticBlock containing DataMappings for applying scenario data

 ScenarioGenerator * scenario_generator = nullptr;
 ///< The ScenarioGenerator for automatic scenario application (owned)

 std::vector< double > v_scenario_probability;
 ///< The probability of each scenario, empty if there is no ScenarioGenerator

 std::vector< std::unique_ptr< AbstractPath > > v_paths_to_static_vars;

/*--------------------------------------------------------------------------*/
 /// the terms of the cost of a design taken out of the leaves: the
 /// LinearFunction, the Variable and its coefficient
 using BendersCost = std::vector<
		     std::tuple< LinearFunction * , ColVariable * , double > >;

 /// adds to \p b a static group \p name of copies of the Variable \p ref,
 /// with the integrality of each if \p integer and, as the static
 /// Constraint group \p bname, its box, i.e., the intersection of its
 /// bounds with those it is given as OneVarConstraint; returns the copies
 /// [see get_Benders_form()]
 static std::vector< ColVariable > * add_Benders_copies(
			       AbstractBlock * b ,
			       const std::vector< ColVariable * > & ref ,
			       const std::string & name ,
			       const std::string & bname ,
			       bool integer = true );

 /// takes the term of \p var out of the LinearFunction of the Objective it
 /// is active in, by setting its coefficient to 0, records it in \p cost,
 /// and returns its coefficient times the weight of that Objective in
 /// \p upto [see Block::get_objective_weight()], or 0 if there is none
 static double take_Benders_cost( ColVariable * var , const Block * upto ,
				  BendersCost & cost );

 /// writes back into the leaves the terms that take_Benders_cost() took
 static void give_back_Benders_cost( BendersCost & cost );

 /// deletes \p form, out of which the leaves must have been taken, its
 /// rows taken out of the Variable they are on and the Objective of it and
 /// of its sub-Block deleted too, which an AbstractBlock does not delete
 /// [see give_back_Benders_form()]
 static void delete_Benders_form( AbstractBlock * form );

 /// gives \p b the Objective min c x + 0 z of a master of the Benders form,
 /// each master Variable entering it, those that cost nothing with a zero
 /// coefficient [see get_Benders_form()]
 static void add_Benders_objective( Block * b ,
				    std::vector< ColVariable > & x ,
				    const std::vector< double > & c ,
				    std::vector< ColVariable > * z = nullptr );

 /// adds to \p b the dynamic group \p name of the rows u_j - z_j <= 0 if
 /// \p monotone, u_j - z_j = 0 otherwise, the coupling of a copy u to its
 /// master z; the inequality is exact only under the hypothesis of
 /// monotone recourse, a relaxation otherwise [see get_Benders_form()]
 static void add_Benders_link( AbstractBlock * b ,
			       const std::vector< ColVariable * > & u ,
			       const std::vector< ColVariable * > & z ,
			       const std::string & name , bool monotone );

 /// whether bit 1 of the f_static_constraints_Configuration of the
 /// BlockConfig declares the recourse monotone [see get_Benders_form()]
 bool monotone_recourse( void ) const;

 /// the pointers to the Variable of \p v
 static std::vector< ColVariable * > Benders_pointers(
					    std::vector< ColVariable > & v );

 /// moves \p leaf into a new wrapper, a sub-Block of \p father, which
 /// carries the weight of the ancestors of the leaf below \p upto and an
 /// empty Objective that says which way the subproblem goes, and records
 /// the father of the leaf in \p fathers; returns the wrapper
 static AbstractBlock * add_Benders_wrapper( AbstractBlock * father ,
					  Block * leaf , const Block * upto ,
					  std::vector< Block * > & fathers );

 /// takes the leaf out of \p wrapper, which must then not delete it, and
 /// gives it back to \p father
 static void give_back_Benders_leaf( Block * wrapper , Block * father );
 ///< The AbstractPath to the affected here-and-now static ColVariable

 std::vector< std::unique_ptr< AbstractPath > > v_paths_to_dynamic_vars;
 ///< The AbstractPath to the affected here-and-now dynamic ColVariable

/*------------------------------- constraints ------------------------------*/

 ///< the here-and-now equality constraints
 boost::multi_array< std::vector< FRowConstraint > , 2 > here_and_now_const;

/*--------------------------------------------------------------------------*/
/*--------------------- PRIVATE PART OF THE CLASS --------------------------*/
/*--------------------------------------------------------------------------*/

 private:

/*--------------------------------------------------------------------------*/
/*---------------------------- PRIVATE METHODS -----------------------------*/
/*--------------------------------------------------------------------------*/

//  /// apply scenarios to all blocks using the ScenarioGenerator
//  /** This private helper method applies scenario data to all block copies
//   * using the configured ScenarioGenerator. It is called during
//   deserialization * or when blocks are created if a generator is available.
//   *
//   * @param issuePMod Indicates if and how a "physical" Modification should
//   * be issued.
//   * @param issueAMod Indicates if and how an "abstract" Modification should
//   * be issued.
//   *
//   * @throw std::logic_error If no ScenarioGenerator is configured
//   */
//  void apply_scenarios_from_generator(
//    c_ModParam issuePMod = eNoBlck ,
//    c_ModParam issueAMod = eNoBlck );

/*--------------------------------------------------------------------------*/
/*---------------------------- PRIVATE FIELDS ------------------------------*/
/*--------------------------------------------------------------------------*/

 ///< bit-wise coded: what abstract is there
 unsigned char AR{};

 static constexpr unsigned char HasVar = 1;
 ///< first bit of AR == 1 if the Variables have been constructed

 static constexpr unsigned char HasCst = 2;
 ///< second bit of AR == 1 if the Constraints have been constructed

 static constexpr unsigned char HasObj = 4;
 ///< third bit of AR == 1 if the Objective has been constructed

 std::vector< Block * > v_Benders_father;
 ///< the father of each leaf before get_Benders_form() moved it

 BendersCost v_Benders_cost;
 ///< the terms of the cost of the design taken out of the leaves

 SMSpp_insert_in_factory_h;

 }; // end( class TwoStageStochasticBlock )

/*--------------------------------------------------------------------------*/
/*--------------------------------------------------------------------------*/
/*---------------- CLASS TwoStageStochasticBlockSolution -------------------*/
/*--------------------------------------------------------------------------*/
/** The TwoStageStochasticBlockSolution class derives from Solution and
 * implements it for TwoStageStochasticBlock. As such it may contain any of:
 *
 * - one single copy of the values of the here_and_now variables;
 *
 * - the complete Solution for all the Block corresponding to each individual
 *   scenario;
 *
 * - the dual variables of the non-anticipativity constraints. */

class TwoStageStochasticBlockSolution : public Solution
{

/*--------------------------------------------------------------------------*/
/*----------------------- PUBLIC PART OF THE CLASS -------------------------*/
/*--------------------------------------------------------------------------*/

 public:

/*------------------------------- FRIENDS ----------------------------------*/

 friend TwoStageStochasticBlock;  ///< make TwoStageStochasticBlock friend

/*------ CONSTRUCTING AND DESTRUCTING TwoStageStochasticBlockSolution ------*/

 /// constructor

 explicit TwoStageStochasticBlockSolution( void ) : Solution() ,
  f_inner_Config( nullptr ) {}

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -*/
 /// deserialize a TwoStageStochasticBlockSolution from a netCDF::NcGroup

 void deserialize( const netCDF::NcGroup & group ) override;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -*/
 /// destructor

 ~TwoStageStochasticBlockSolution() override {
  for( auto si : v_scenario_solutions )
   delete( si );
  delete( f_inner_Config );
  }

/*- METHODS DESCRIBING THE BEHAVIOR OF A TwoStageStochasticBlockSolution ---*/

 void read( const Block * block ) override final;

 void write( Block * block ) override final;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -*/
 /// serialize a TwoStageStochasticBlockSolution into a netCDF::NcGroup
 /** Serialize a TwoStageStochasticBlockSolution into a netCDF::NcGroup. The
  * format is the following:
  *
  * - The dimension "TotalNumberHereAndNow" containing the total number of
  *   here_and_now variables. The dimension is mandatory if either
  *   "HereAndNow" or "DualValues" exist, and optional otherwise.
  *
  * - The variable "HereAndNow", of type netCDF::NcDouble and indexed over
  *   "TotalNumberHereAndNow". It contains the values of the here_and_now
  *   variables, in row-major format (first all the variables of the first
  *   group, then all the variables of the second group, ...), with
  *   "HereAndNowStart" [see below] used to tell where each group starts
  *   (and therefore ends). The variable is optional, but if it exists then
  *   also the dimensios "NumberHereAndNow" and "TotalNumberHereAndNow" must
  *   exist.
  *
  * - The dimension "NumberHereAndNowGroups" containing the number of groups
  *   of here_and_now variables. The dimension is optional, if it is not
  *   there and "HereAndNow" esists it is taken to be 1 (only one group).
  *
  * - The variable "HereAndNowStart", of type netCDF::NcInt and indexed over
  *   "NumberHereAndNow". The values of the i-th group are saved into the
  *   elements of HereAndNow[] with indices in the closed-open interval
  *   [ HereAndNowStart[ i ] , HereAndNowStart[ i + 1 ] ), except for the
  *   last group for which HereAndNowStart[ i + 1 ] is undefined and whose
  *   elements are saved into the elements of HereAndNow[] with indices in
  *   the interval [ HereAndNowStart[ i ] , TotalNumberHereAndNow ). The
  *   variable is optional, but it must exist if "HereAndNow" exists.
  *
  * - The dimension "NumberScenarios" containing the number of scenarios. The
  *   dimension is mandatory if either "ScenarioSolution_0" of
  *   "ScenarioSolutionPrefix" (see below) are there and optional otherwise.
  *
  * - If "NumberScenarios" is defined, optional Solution data for the
  *   sub-Block corresponding to each scenarios, under two possible
  *   alternative forms:
  *
  *   = either the optional string "ScenarioSolutionPrefix", meaning that
  *     the Solution for each scenario object for the sub-Block
  *     corresponding to scenario T = 0, ..., NumberScenarios - 1, is saved
  *     into the file with name "ScenarioSolutionPrefix_T.nc4"; these files
  *     must then exist;
  *
  *   = or the group "ScenarioSolution", in which the Solution objects of
  *     all the scenarios are stacked [see write_stacked() in SMSnetCDF.h],
  *     so that the file has the groups of the Solution of one scenario (of
  *     one per netCDF tree, if they differ), however many the scenarios;
  *
  *   = or the groups "ScenarioSolution_T" for T = 0, ..., NumberScenarios
  *     - 1, each containing the Solution object for the sub-Block
  *     corresponding to scenario T. The groups are optional but either they
  *     are all there or none is, hence one can just check the esistence of
  *     Solution_0: if it exists then all other ones, and the dimension
  *     "NumberScenarios", must exist.
  *
  *   During deserialize(), the first form is checked first, then the
  *   second and then the third, and if none exists no Solution data is
  *   present. During serialize(), the format is chosen by the current value
  *   of the f_scenario_solution_fprefix field (see set_inner_Config()): if
  *   it is empty() then the second (stacked) format is used, otherwise the
  *   first (file-based) is.
  *
  * - The variable "DualValues",  of type netCDF::NcDouble indiced over both
  *   the dimensions "TotalNumberHereAndNow" and "NumberScenarios", such that
  *   DualValues[ i ][ s ] contains the optimal value of the dual variable
  *   corresponding to the non-anticipaticity constraint regarding the
  *   here_and_now variable i (with the same ordering as that of "HereAndNow")
  *   for scenario s. There are two forms of these constraints, so the actual
  *   values will depend on which form was chosen when the
  *   TwoStageStochasticBlock was built, but in alla cases notice that there
  *   are NumberScenarios - 1 non-anticipaticity constraints regarding each
  *   variable. The variable is optional. */

 void serialize( netCDF::NcGroup & group ) const override;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -*/

 TwoStageStochasticBlockSolution * scale( double factor ) const override;

 void sum( const Solution * solution , double multiplier ) override;

 TwoStageStochasticBlockSolution * clone( bool empty = false ) const override;

/*--------------------------------------------------------------------------*/
 /// set the inner Config
 /** Sets the f_inner_Config field, which is used in read() to Config-ure the
  * Solution to the inner Block. If \p cfg is a
  * SimpleConfiguration< std::pair< std::string , Configuration * > >, then
  * cfg->first is used to fill the f_scenario_solution_fprefix field, which
  * then means that in deserialize() the Solution to the scenario Block is
  * written into files with that as a prefix rather than as sub-groups; see
  * the comments to serialize(). The TwoStageStochasticBlockSolution keeps
  * a copy of its own of the Configuration (that of cfg->second in the case
  * above), deleted with it and copied by clone(): \p cfg stays of the
  * caller. */

 void set_inner_Config( Configuration * cfg ) {
  using SCPSCp = SimpleConfiguration< std::pair< std::string ,
                                                 Configuration * > >;
  if( auto sscfg = dynamic_cast< SCPSCp * >( cfg ) ) {
   f_scenario_solution_fprefix = sscfg->f_value.first;
   cfg = sscfg->f_value.second;
   }

  delete( f_inner_Config );
  f_inner_Config = cfg ? cfg->clone() : nullptr;
  }

/*-------------------- PROTECTED PART OF THE CLASS -------------------------*/

 protected:

/*-------------------------- PROTECTED METHODS -----------------------------*/

 void print( std::ostream &output ) const override {
  output << "TwoStageStochasticBlockSolution [" << this << "]: " << std::endl;
  }

/*---------------------- PRIVATE PART OF THE CLASS -------------------------*/

 private:

/*---------------------------- PRIVATE FIELDS ------------------------------*/

 std::vector< std::vector< double > > v_here_and_now;
 ///< values of here_and_now variables, divided into their groups

 Configuration * f_inner_Config;
 ///< the Configuration for scenario Solution, owned

 std::vector< Solution * > v_scenario_solutions;
 ///< solutions for each scenario

 std::string f_scenario_solution_fprefix;
 ///< the prefix for the filenames containing the scenario solutions

 std::vector< std::vector< double > > v_dual_values;
 ///< dual values of the non-anticipativity constraints, one vector for each
 ///< scenario t > 0 and group i of here-and-now variables (at position
 ///< t * NumberHereAndNowGroups + i, the scenario being counted from 0), in
 ///< the order of the variables of the group; empty if not saved

/*--------------------------------------------------------------------------*/

 SMSpp_insert_in_factory_h;

/*--------------------------------------------------------------------------*/

 };  // end( class( TwoStageStochasticBlockSolution ) )

/*--------------------------------------------------------------------------*/
/*--------------------------------------------------------------------------*/

}  // end( namespace SMSpp_di_unipi_it )

/*--------------------------------------------------------------------------*/

#endif /* TwoStageStochasticBlock.h included */

/*--------------------------------------------------------------------------*/
/*----------------- End File TwoStageStochasticBlock.h ---------------------*/
/*--------------------------------------------------------------------------*/
