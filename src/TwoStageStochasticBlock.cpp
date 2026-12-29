/*--------------------------------------------------------------------------*/
/*-------------------- File TwoStageStochasticBlock.cpp --------------------*/
/*--------------------------------------------------------------------------*/
/** @file
 * Implementation of the TwoStageStochasticBlock class.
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
/*---------------------------- IMPLEMENTATION ------------------------------*/
/*--------------------------------------------------------------------------*/
/*------------------------------ INCLUDES ----------------------------------*/
/*--------------------------------------------------------------------------*/

#include "TwoStageStochasticBlock.h"

#include "AbstractBlock.h"

#include "DataMapping.h"

#include "FRealObjective.h"

#include "FRowConstraint.h"

#include "LinearFunction.h"

#include "OneVarConstraint.h"

#include <functional>

/*--------------------------------------------------------------------------*/
/*------------------------- NAMESPACE AND USING ----------------------------*/
/*--------------------------------------------------------------------------*/

using namespace SMSpp_di_unipi_it;

/*--------------------------------------------------------------------------*/
/*----------------------------- STATIC MEMBERS -----------------------------*/
/*--------------------------------------------------------------------------*/

// register TwoStageStochasticBlock to the Block factory
SMSpp_insert_in_factory_cpp_1( TwoStageStochasticBlock );

// register TwoStageStochasticBlockSolution to the Solution factory
SMSpp_insert_in_factory_cpp_0( TwoStageStochasticBlockSolution );

/*--------------------------------------------------------------------------*/
/*-------------------- METHODS of TwoStageStochasticBlock ------------------*/
/*--------------------------------------------------------------------------*/

TwoStageStochasticBlock::~TwoStageStochasticBlock()
{
 Constraint::clear( here_and_now_const );

 for( auto & block : v_Block )
  delete( block );
 v_Block.clear();

 delete( scenario_generator );
 delete( stochastic_block );
}

/*--------------------------------------------------------------------------*/
/*-------------------------- OTHER INITIALIZATIONS -------------------------*/
/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::generate_abstract_variables(
						        Configuration * stvv )
{
 if( variables_generated() ) // variables have already been generated
  return;                    // nothing to do

 // Call base class to generate variables in all sub-blocks
 Block::generate_abstract_variables( stvv );

 // Mark variables as generated
 set_variables_generated();

} // end( TwoStageStochasticBlock::generate_abstract_variables )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::generate_abstract_constraints(
						        Configuration * stcc )
{
 if( constraints_generated() ) // constraints have already been generated
  return;                     // nothing to do

 // Ensure variables are generated first
 if( ! variables_generated() ) generate_abstract_variables();

 bool gen_seq_anchr_cnstrs = false; // 0: anchor (default), 1: sequential
 if( ( ! stcc ) && f_BlockConfig )
  stcc = f_BlockConfig->f_static_constraints_Configuration;
 if( auto sci = dynamic_cast< SimpleConfiguration< int > * >( stcc ) )
  gen_seq_anchr_cnstrs = sci->f_value & 1;  // bit 1 is the monotone one

 // Precompute variables for each scenario t, path i, and variable j
 boost::multi_array< std::vector< ColVariable * > , 2 > here_and_now_vars;
 here_and_now_vars.resize(
   boost::extents[ get_number_scenarios() ][ v_paths_to_static_vars.size() ] );

 for( int t = 0 ; t < get_number_scenarios() ; ++t ) {
  // generate the sub-Block's own constraints first, then resolve the
  // here-and-now paths against its representative here-and-now Block (which
  // is the sub-Block itself here, but a nested one in derived classes); the
  // sub-Block reads its own Configuration, stcc being that of this Block
  // (anchor or sequential), which a sub-Block would read as its own
  get_sub_Block( t )->generate_abstract_constraints();
  auto block = get_first_stage_block( t );
  for( int i = 0 ; i < v_paths_to_static_vars.size() ; ++i ) {
   auto number_variables =
     v_paths_to_static_vars[ i ]->get_number_elements< ColVariable >( block );
   here_and_now_vars[ t ][ i ].resize( number_variables );
   // the j-th element of the path, which with an explicit subset is not the
   // j-th one after the first; an element that does not exist, e.g., an
   // index past the end of its group, would make a constraint on nothing
   for( int j = 0 ; j < number_variables ; j++ ) {
    here_and_now_vars[ t ][ i ][ j ] =
     v_paths_to_static_vars[ i ]->get_element< ColVariable >( block , j );
    if( ! here_and_now_vars[ t ][ i ][ j ] )
     throw( std::invalid_argument( "TwoStageStochasticBlock::"
             "generate_abstract_constraints: element " + std::to_string( j ) +
             " of the here-and-now path " + std::to_string( i ) +
             " is no ColVariable of scenario " + std::to_string( t ) ) );
    }
  }
 }

 // No need for here-and-now constraints when there are no first-stage
 // variables or only a single scenario; degenerate multi_array dimensions
 // (e.g. [N][0]) confuse Solver-side scanners that walk over the buffer.
 if( v_paths_to_static_vars.empty() || ( get_number_scenarios() <= 1 ) ) {
  set_constraints_generated();
  return;
  }

 here_and_now_const.resize(
   boost::extents[ get_number_scenarios() -
		   1 ][ v_paths_to_static_vars.size() ] );

 LinearFunction::v_coeff_pair vars;

 if( gen_seq_anchr_cnstrs ) { // sequential constraints

  // loop through each scenario, except the last one
  // scenario_0 = scenario_1
  // scenario_1 = scenario_2
  // . . .
  // scenario_i-1 = scenario_i
  for( int t = 0 ; t < get_number_scenarios() - 1 ; ++t ) {
   // loop through each here-and-now variable
   for( int i = 0 ; i < v_paths_to_static_vars.size() ; ++i ) {
    here_and_now_const[ t ][ i ].resize( here_and_now_vars[ t ][ i ].size() );
    for( int j = 0 ; j < here_and_now_vars[ t ][ i ].size() ; j++ ) {
     // create a constraint that ensures the j-th variable at the t-th
     // scenario...
     vars.push_back( std::make_pair( here_and_now_vars[ t ][ i ][ j ] ,
				     1.0 ) );
     // ... is equal to the same j-th variable at (t+1)-th scenario
     vars.push_back( std::make_pair( here_and_now_vars[ t + 1 ][ i ][ j ] ,
                                     -1.0 ) );

     here_and_now_const[ t ][ i ][ j ].set_both( 0.0 );
     here_and_now_const[ t ][ i ][ j ].set_function(
       new LinearFunction( std::move( vars ) ) );
    }
   }
  }

 }
 else {   // anchor constraints

  // loop through each scenario, starting from the second one
  // scenario_0 = scenario_1
  // scenario_0 = scenario_2
  // . . .
  // scenario_0 = scenario_i
  for( int t = 1 ; t < get_number_scenarios() ; ++t ) {
   // loop through each here-and-now variable
   for( int i = 0 ; i < v_paths_to_static_vars.size(); ++i ) {
    here_and_now_const[ t -
			1 ][ i ].resize( here_and_now_vars[ t ][ i ].size() );
    for( int j = 0 ; j < here_and_now_vars[ t ][ i ].size() ; j++ ) {
     // create a constraint that ensures the j-th variable at the first
     // scenario...
     vars.push_back( std::make_pair( here_and_now_vars[ 0 ][ i ][ j ] ,
				     1.0 ) );
     // ... is equal to the same j-th variable at t-th scenario
     vars.push_back( std::make_pair( here_and_now_vars[ t ][ i ][ j ] ,
				     -1.0 ) );

     here_and_now_const[ t - 1 ][ i ][ j ].set_both( 0.0 );
     here_and_now_const[ t - 1 ][ i ][ j ].set_function(
       new LinearFunction( std::move( vars ) ) );
    }
   }
  }
 }

 add_static_constraint( here_and_now_const , "Here_and_Now_Const" );

 set_constraints_generated();
} // end( TwoStageStochasticBlock::generate_abstract_constraints )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::generate_objective( Configuration * objc )
{
 if( objective_generated() ) // objective has already been generated
  return;                   // nothing to do

 // First, generate objectives for all scenario blocks
 for( auto * block : v_Block ) {
  if( block ) block->generate_objective( objc );
 }

 // the probabilities are the weights of the Objective of the scenarios
 // [see deserialize()], which the Solver apply: the objectives are summed
 Block::generate_objective( objc );

 set_objective_generated();

} // end( TwoStageStochasticBlock::generate_objective )

/*--------------------------------------------------------------------------*/
/*------ METHODS FOR READING THE DATA OF THE TwoStageStochasticBlock -------*/
/*--------------------------------------------------------------------------*/

int TwoStageStochasticBlock::get_objective_sense( void ) const
{
 try {
  auto sub_Block = get_sub_Block( 0 );
  if( sub_Block ) return( sub_Block->get_objective_sense() );
 } catch( ... ) {}
 return( Objective::eUndef );
}

/*--------------------------------------------------------------------------*/

Block *TwoStageStochasticBlock::get_sub_Block( Index scenario ) const
{
 if( scenario >= get_number_scenarios() )
  throw(std::invalid_argument(
   "TwoStageStochasticBlock::get_sub_Block: invalid scenario " +
   std::to_string( scenario ) ) );
 return( v_Block[ scenario ] );
}

/*--------------------------------------------------------------------------*/

std::vector< ColVariable * >
TwoStageStochasticBlock::get_first_stage_variables( void ) const
{
 std::vector< ColVariable * > first_stage_vars;

 // Check if variables have been generated
 if( ( ! variables_generated() ) || v_Block.empty() ||
   v_paths_to_static_vars.empty() ) {
  return( first_stage_vars ); // Return empty vector
 }

 // Get the first scenario's here-and-now Block (all scenarios share the same
 // first-stage variables due to non-anticipativity constraints)
 Block * scenario_0_block = get_first_stage_block( 0 );
 if( ! scenario_0_block ) {
  return( first_stage_vars ); // Return empty vector
 }

 // Iterate through all AbstractPaths to static (first-stage) variables
 for( const auto & path : v_paths_to_static_vars ) {
  // Get the number of variables this path points to
  auto num_vars = path->get_number_elements< ColVariable >( scenario_0_block );

  // Add all variables from this path to our result vector
  for( Index j = 0 ; j < num_vars ; ++j )
   first_stage_vars.push_back(
                    path->get_element< ColVariable >( scenario_0_block , j ) );
 }

 return( first_stage_vars );
}

/*--------------------------------------------------------------------------*/

bool TwoStageStochasticBlock::monotone_recourse( void ) const
{
 if( f_BlockConfig )
  if( auto sci = dynamic_cast< SimpleConfiguration< int > * >(
		       f_BlockConfig->f_static_constraints_Configuration ) )
   return( sci->f_value & 2 );
 return( false );
 }

/*--------------------------------------------------------------------------*/

AbstractBlock * TwoStageStochasticBlock::get_Benders_form( void )
{
 const Index L = get_number_leaves();

 std::vector< std::vector< ColVariable * > > xk( L );
 for( Index l = 0 ; l < L ; ++l ) {
  auto leaf = get_leaf_block( l );
  if( ! leaf )
   return( nullptr );

  for( const auto & p : v_paths_to_static_vars ) {
   const auto nv = p->get_number_elements< ColVariable >( leaf );
   for( Index j = 0 ; j < nv ; ++j )
    xk[ l ].push_back( p->get_element< ColVariable >( leaf , j ) );
   }
  }

 const Index n = L ? xk[ 0 ].size() : 0;
 if( ! n )
  return( nullptr );

 for( Index l = 1 ; l < L ; ++l )
  if( xk[ l ].size() != n )
   return( nullptr );

 const bool monotone = monotone_recourse();

 auto root = new AbstractBlock();
 auto x = add_Benders_copies( root , xk[ 0 ] , "x" , "design bound" );

 // the cost of the design, taken out of the Objective of every leaf and
 // recorded, so that give_back_Benders_form() can write it back
 v_Benders_cost.clear();
 std::vector< double > cost( n , 0 );
 for( Index l = 0 ; l < L ; ++l )
  for( Index j = 0 ; j < n ; ++j )
   cost[ j ] += take_Benders_cost( xk[ l ][ j ] , this , v_Benders_cost );

 add_Benders_objective( root , *x , cost );
 const auto xp = Benders_pointers( *x );

 // one sub-Block per leaf, a wrapper with the coupling
 v_Benders_father.clear();
 for( Index l = 0 ; l < L ; ++l ) {
  auto sub = add_Benders_wrapper( root , get_leaf_block( l ) , this ,
				  v_Benders_father );
  add_Benders_link( sub , xk[ l ] , xp , "link" , monotone );
  }

 return( root );

 }  // end( TwoStageStochasticBlock::get_Benders_form )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::give_back_Benders_form( AbstractBlock * form )
{
 if( ! form )
  return;

 // each leaf goes back under its father, out of a wrapper that must not
 // delete it with itself
 const auto & subs = form->get_nested_Blocks();
 if( subs.size() != v_Benders_father.size() )
  throw( std::invalid_argument( "TwoStageStochasticBlock::"
                                "give_back_Benders_form: not the form of "
                                "this TwoStageStochasticBlock" ) );

 for( Index l = 0 ; l < subs.size() ; ++l )
  give_back_Benders_leaf( subs[ l ] , v_Benders_father[ l ] );

 // the coupling refers to the Variable of the leaves, which are alive,
 // and it is taken out of them before the form goes
 delete_Benders_form( form );

 // the cost of the design back where it was
 give_back_Benders_cost( v_Benders_cost );
 v_Benders_father.clear();

 }  // end( TwoStageStochasticBlock::give_back_Benders_form )

/*--------------------------------------------------------------------------*/

std::vector< ColVariable > * TwoStageStochasticBlock::add_Benders_copies(
			       AbstractBlock * b ,
			       const std::vector< ColVariable * > & ref ,
			       const std::string & name ,
			       const std::string & bname , bool integer )
{
 const Index n = ref.size();

 /* the box of a design Variable is not on the Variable: the units state it
  * as a OneVarConstraint of their own, which is one of the "active stuff" of
  * the Variable, so the bounds are collected from there and intersected with
  * whatever the Variable itself declares */

 auto x = new std::vector< ColVariable >( n );
 auto bnd = new std::vector< BoxConstraint >( n );

 for( Index j = 0 ; j < n ; ++j ) {
  auto lo = ref[ j ]->get_lb() , up = ref[ j ]->get_ub();
  for( Index a = 0 ; a < ref[ j ]->get_num_active() ; ++a )
   if( auto ovc = dynamic_cast< OneVarConstraint * >(
                                              ref[ j ]->get_active( a ) ) ) {
    lo = std::max( lo , double( ovc->get_lhs() ) );
    up = std::min( up , double( ovc->get_rhs() ) );
    }

  // a design that counts modules is integer in the master as in the leaves
  if( integer && ref[ j ]->is_integer() )
   ( *x )[ j ].is_integer( true , eNoMod );

  ( *bnd )[ j ].set_variable( & ( *x )[ j ] );
  ( *bnd )[ j ].set_lhs( lo );
  ( *bnd )[ j ].set_rhs( up );
  }

 // b disposes of both, as an AbstractBlock deletes only the containers it
 // is told how to [see BaseGroup::set_storage_deleter()]
 b->add_static_variable( *x , std::string( name ) );
 b->get_static_variable_groups().back()->set_storage_deleter(
					       [ x ]( void ) { delete x; } );
 b->add_static_constraint( *bnd , std::string( bname ) );
 b->get_static_constraint_groups().back()->set_storage_deleter(
					     [ bnd ]( void ) { delete bnd; } );
 return( x );

 }  // end( TwoStageStochasticBlock::add_Benders_copies )

/*--------------------------------------------------------------------------*/

double TwoStageStochasticBlock::take_Benders_cost( ColVariable * var ,
						    const Block * upto ,
						    BendersCost & cost )
{
 for( Index a = 0 ; a < var->get_num_active() ; ++a ) {
  auto obj = dynamic_cast< FRealObjective * >( var->get_active( a ) );
  if( ! obj )
   continue;

  if( auto lf = dynamic_cast< LinearFunction * >( obj->get_function() ) ) {
   // the term enters the master with the weight of its Objective in upto
   // [see Block::set_objective_weight()], the probability of the scenario
   // comprised; the coefficient is set to 0 rather than the Variable taken
   // out, as a Block with a physical representation of its Objective (e.g.,
   // a BinaryKnapsackBlock) translates a change of a coefficient into its
   // data, but not necessarily the removal of a Variable, which would leave
   // there the cost that the master pays already
   const double w = obj->get_Block()->get_objective_weight( upto );
   const auto i = lf->is_active( var );
   if( i < Inf< Index >() ) {
    const double c = lf->get_v_var()[ i ].second;
    cost.emplace_back( lf , var , c );
    lf->modify_coefficient( i , 0 );
    return( w * c );
    }
   }
  break;
  }
 return( 0 );

 }  // end( TwoStageStochasticBlock::take_Benders_cost )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::give_back_Benders_cost( BendersCost & cost )
{
 for( auto & [ lf , var , coeff ] : cost ) {
  const auto i = lf->is_active( var );
  if( i < Inf< Index >() )
   lf->modify_coefficient( i , coeff );
  else
   lf->add_variable( var , coeff );
  }
 cost.clear();
 }

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::add_Benders_objective( Block * b ,
					   std::vector< ColVariable > & x ,
					   const std::vector< double > & c ,
					   std::vector< ColVariable > * z )
{
 /* Every master Variable enters the Objective, those that cost nothing with
  * a zero coefficient: a bundle solving the master in its sparse mode asks
  * its linear part to cover all the Variable the value functions are active
  * in, and they are active in all of them. */

 auto lf = new LinearFunction();
 for( Index j = 0 ; j < x.size() ; ++j )
  lf->add_variable( & x[ j ] , c[ j ] );
 if( z )
  for( auto & v : *z )
   lf->add_variable( & v , 0 );

 auto obj = new FRealObjective( b , lf );
 obj->set_sense( Objective::eMin );
 b->set_objective( obj );

 }  // end( TwoStageStochasticBlock::add_Benders_objective )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::add_Benders_link( AbstractBlock * b ,
				       const std::vector< ColVariable * > & u ,
				       const std::vector< ColVariable * > & z ,
				       const std::string & name ,
				       bool monotone )
{
 auto cns = new std::list< FRowConstraint >( u.size() );
 Index j = 0;
 for( auto & c : *cns ) {
  auto lf = new LinearFunction();
  lf->add_variable( u[ j ] , 1 );
  lf->add_variable( z[ j ] , -1 );
  c.set_function( lf );
  c.set_lhs( monotone ? - Inf< double >() : 0 );
  c.set_rhs( 0 );
  ++j;
  }
 b->add_dynamic_constraint( *cns , std::string( name ) );
 b->get_dynamic_constraint_groups().back()->set_storage_deleter(
					     [ cns ]( void ) { delete cns; } );

 }  // end( TwoStageStochasticBlock::add_Benders_link )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::delete_Benders_form( AbstractBlock * form )
{
 /* The rows of the form are emptied first, which takes them out of the
  * Constraint the Variable of the leaves are active in: the destructor of
  * an AbstractBlock only clear()-s them, which is right for the Variable
  * that go with it but would leave the leaves with rows that are no longer
  * there. The Objective of the form and of its sub-Block, given to them by
  * set_objective(), are not deleted by an AbstractBlock, hence they are
  * deleted here, once the destructor has clear()-ed them. */

 std::vector< Objective * > objs;
 std::function< void( Block * ) > empty = [ & ]( Block * b ) {
  auto rows = [ & ]( const Vec_Group & groups ) {
   for( const auto & group : groups )
    if( group && ( ! group->is_indirect() ) )
     group->for_each_as< FRowConstraint >( []( FRowConstraint & row ) {
      row.set_function( nullptr , eNoMod );
      } );
   };
  rows( b->get_static_constraint_groups() );
  rows( b->get_dynamic_constraint_groups() );
  if( b->get_objective() )
   objs.push_back( b->get_objective() );
  for( auto sb : b->get_nested_Blocks() )
   empty( sb );
  };
 empty( form );

 delete form;

 for( auto obj : objs )
  delete obj;

 }  // end( TwoStageStochasticBlock::delete_Benders_form )

/*--------------------------------------------------------------------------*/

std::vector< ColVariable * > TwoStageStochasticBlock::Benders_pointers(
					     std::vector< ColVariable > & v )
{
 std::vector< ColVariable * > p;
 p.reserve( v.size() );
 for( auto & x : v )
  p.push_back( & x );
 return( p );
 }

/*--------------------------------------------------------------------------*/

AbstractBlock * TwoStageStochasticBlock::add_Benders_wrapper(
					  AbstractBlock * father ,
					  Block * leaf , const Block * upto ,
					  std::vector< Block * > & fathers )
{
 /* the wrapper carries the weight of the ancestors of the leaf below upto,
  * which the leaf leaves behind while keeping its own */

 auto sub = new AbstractBlock( father );
 const double wa = leaf->get_objective_weight( upto ) /
                   leaf->get_objective_weight();
 if( wa != 1 )
  sub->set_objective_weight( wa );

 /* the wrapper adds nothing to the Objective of the leaf, but it has to say
  * which way the subproblem goes: a Block with no Objective answers eUndef,
  * and the sign of the cuts is read off that */

 auto sof = new FRealObjective();
 sof->set_function( new LinearFunction() );
 sof->set_sense( Objective::eMin );
 sub->set_objective( sof );

 fathers.push_back( leaf->get_f_Block() );
 leaf->set_f_Block( sub );
 sub->add_nested_Block( leaf );
 father->add_nested_Block( sub );
 return( sub );

 }  // end( TwoStageStochasticBlock::add_Benders_wrapper )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::give_back_Benders_leaf( Block * wrapper ,
						      Block * father )
{
 auto & nested = static_cast< AbstractBlock * >( wrapper
						)->access_nested_Blocks();
 for( auto leaf : nested )
  leaf->set_f_Block( father );
 nested.clear();
 }

/*--------------------------------------------------------------------------*/
/*----------------------- Methods for handling Solution --------------------*/
/*--------------------------------------------------------------------------*/

Solution * TwoStageStochasticBlock::get_Solution( Configuration * solc ,
                                                  bool emptys )
{
 Index wsol = 3;
 auto * sol = new TwoStageStochasticBlockSolution;

 if( ( ! solc ) && f_BlockConfig )
  solc = f_BlockConfig->f_solution_Configuration;

 if( auto config = dynamic_cast< SimpleConfiguration< int > * >( solc ) ) {
  wsol = config->f_value & 7;        // only save the first three bits
  int wssol = config->f_value >> 3;  // shift right clearing them
  if( wssol ) {  // the Solution keeps a copy of its own
   SimpleConfiguration< int > inner( wssol );
   sol->set_inner_Config( & inner );
   }
  }
 else
  if( auto config =
      dynamic_cast< SimpleConfiguration< std::pair< int , Configuration * >
                                         > * >( solc ) ) {
   wsol = config->f_value.first;
   sol->set_inner_Config( config->f_value.second );
   }

 if( wsol & 1 )
  sol->v_here_and_now.resize( v_paths_to_static_vars.size() );

 if( wsol & 2 )
  sol->v_scenario_solutions.resize( get_number_scenarios() );

 if( wsol & 4 )  // only marks them: read() sizes them on the constraints
  sol->v_dual_values.resize( 1 );
 if( ! emptys )
  sol->read( this );

 return( sol );

 }  // end( TwoStageStochasticBlock::get_Solution )

/*--------------------------------------------------------------------------*/
/*------- METHODS FOR PRINTING & SAVING THE TwoStageStochasticBlock --------*/
/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::print( std::ostream & output , char vlvl ) const
{
 output << std::endl << "TwoStageStochasticBlock with ";

 if( v_Block.empty() )
  output << "no inner Block";
 else
  output << v_Block.size() << " sub-Block" << std::endl;
}  // end( TwoStageStochasticBlock::print )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::serialize( netCDF::NcGroup & group ) const
{
 Block::serialize( group );

 group.addDim( "NumberScenarios" , f_number_scenarios );

 // the StochasticBlock, which carries the (original) inner Block and the
 // DataMappings; note that the scenario copies in v_Block are NOT
 // serialized, since deserialize() re-creates them from this group
 auto sub_group = group.addGroup( "StochasticBlock" );
 stochastic_block->serialize( sub_group );

 // Serialize the DiscreteScenarioSet if present
 if( scenario_generator ) {
  // Check if it's a DiscreteScenarioSet (could support other types in future)
  auto * dss = dynamic_cast< DiscreteScenarioSet * >(scenario_generator);
  if( dss ) {
   auto scenario_group = group.addGroup( "DiscreteScenarioSet" );
   dss->serialize( scenario_group );
  }
  // Add support for other ScenarioGenerator types here if needed
 }

 // the AbstractPath(s) to the here-and-now (static) variables
 auto static_path_group = group.addGroup( "StaticAbstractPath" );
 AbstractPath::serialize( v_paths_to_static_vars , static_path_group );

}  // end( TwoStageStochasticBlock::serialize )

/*--------------------------------------------------------------------------*/
/*-------------------------- PRIVATE METHODS -------------------------------*/
/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlock::set_scenario_generator(
						ScenarioGenerator * generator )
{
 // Clean up previous generator if any
 if( scenario_generator ) delete scenario_generator;

 scenario_generator = generator;

 // the data of the scenarios are applied when they are created [see
 // deserialize()]; to the scenarios already there, if any, the generator
 // gives their probability, which replaces the one they had in the weight
 // of their Objective [see Block::set_objective_weight()]
 if( ( ! scenario_generator ) || v_Block.empty() )
  return;

 if( scenario_generator->is_pool_initialized() )
  scenario_generator->reset_pool();
 else
  scenario_generator->init_representative_pool( f_number_scenarios );

 std::vector< double > prob;
 prob.reserve( v_Block.size() );
 for( Index i = 0 ; i < v_Block.size() ; ++i ) {
  prob.push_back( scenario_generator->get_current_scenario_probability() );
  if( ( i + 1 < v_Block.size() ) && ( ! scenario_generator->next_scenario() ) )
   throw( std::invalid_argument( "TwoStageStochasticBlock::"
				 "set_scenario_generator: fewer scenarios "
				 "than Block" ) );
  }

 for( Index i = 0 ; i < v_Block.size() ; ++i ) {
  const double old = ( i < v_scenario_probability.size() ) ?
                     v_scenario_probability[ i ] : 1;
  if( prob[ i ] != old )
   v_Block[ i ]->set_objective_weight( v_Block[ i ]->get_objective_weight()
                                       / old * prob[ i ] );
  }
 v_scenario_probability = std::move( prob );

}  // end( TwoStageStochasticBlock::set_scenario_generator )

/*--------------------------------------------------------------------------*/
/*------------- METHODS OF TwoStageStochasticBlockSolution -----------------*/
/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlockSolution::deserialize(
						const netCDF::NcGroup & group )
{
 // call the method of the base class - not, it does nothing
 // Solution::deserialize( group );

 // read dimensions- - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 int tNHaN = 0;  // total number of here_and_now variables
 deserialize_dim( group , "TotalNumberHereAndNow" , tNHaN , true );
 
 int NHaNG = 1;   // number of here_and_now variables groups
 deserialize_dim( group , "NumberHereAndNowGroups" , NHaNG , true );

 // read here_and_now variables- - - - - - - - - - - - - - - - - - - - - - -
 // if "HereAndNow" is not there, v_here_and_now.empty() == true
 if( tNHaN ) {
  if( NHaNG == 1 ) {  // it's a vector
   v_here_and_now.resize( 1 );
   ::deserialize< double >( group , "HereAndNow" , v_here_and_now[ 0 ] ,
			    true );
   if( v_here_and_now[ 0 ].empty() )
    v_here_and_now.clear();
   }
  else                // it's a vector of vectors
   ::deserialize< double >( group , "HereAndNow" , "HereAndNowStart" ,
			    v_here_and_now , true );
  }

 // read scenario solutions- - - - - - - - - - - - - - - - - - - - - - - - -
 int NS = 0;     // number of scenarios
 deserialize_dim( group , "NumberScenarios" , NS , true );

 if( NS ) {
  ::deserialize( group , f_scenario_solution_fprefix ,
		 "ScenarioSolutionPrefix" , true );

  if( auto stack = group.getGroup( "ScenarioSolution" ) ;
      f_scenario_solution_fprefix.empty() && ( ! stack.isNull() ) ) {
   // the solutions of the scenarios stacked [see write_stacked()]
   if( stacked_size( stack ) != std::size_t( NS ) )
    throw( std::invalid_argument(
			  "TwoStageStochasticBlockSolution::deserialize: "
			  "ScenarioSolution stacks " +
			  std::to_string( stacked_size( stack ) ) +
			  " solutions instead of " + std::to_string( NS ) ) );
   v_scenario_solutions.resize( NS );
   for( int i = 0 ; i < NS ; ++i )
    read_stacked( stack , i , [ & ]( const netCDF::NcGroup & sg ) {
     v_scenario_solutions[ i ] = Solution::new_Solution( sg );
     if( ! v_scenario_solutions[ i ] )
      throw( std::invalid_argument(
			  "TwoStageStochasticBlockSolution::deserialize: "
			  "deserialize of the stacked solution " +
			  std::to_string( i ) + " failed" ) );
     } );
   }
  else if( f_scenario_solution_fprefix.empty() ) {
   for( int i = 0 ; i < NS ; ++i ) {
    std::string sgn = "ScenarioSolution_" + std::to_string( i );
    auto sg = group.getGroup( sgn );
    if( sg.isNull() ) {
     if( ! i )
      break;
     else
      throw( std::invalid_argument(
			  "TwoStageStochasticBlockSolution::deserialize: "
                          "group" + sgn + " not present" ) );
     }
    if( ! i )
     v_scenario_solutions.resize( NS );
    if( auto si = Solution::new_Solution( sg ) )
     v_scenario_solutions[ i ] = si;
    else
     throw( std::invalid_argument(
			  "TwoStageStochasticBlockSolution::deserialize: "
			  " deserialize from group " + sgn + " failed" ) );
    }
   }
  else
   for( int i = 0 ; i < NS ; ++i ) {
    std::string sfn = f_scenario_solution_fprefix + "_" +
                      std::to_string( i ) + ".nc4";
    if( auto si = Solution::deserialize( sfn ) )
     v_scenario_solutions[ i ] = si;
    else
     throw( std::invalid_argument(
			  "TwoStageStochasticBlockSolution::deserialize: "
			  " deserialize from file " + sfn + "failed" ) );
    }
  }

 // read the dual variables of non-anticipativity constraints - - - - - - - -
 int tnd = 0;
 deserialize_dim( group , "TotalNumberNonAnticipativityDuals" , tnd , true );
 if( tnd )
  ::deserialize< double >( group , "NonAnticipativityDuals" ,
			   "NonAnticipativityDualsStart" , v_dual_values ,
			   true );

 }  // end( TwoStageStochasticBlockSolution::deserialize )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlockSolution::read( const Block * block )
{
 auto TSSB = dynamic_cast< const TwoStageStochasticBlock * >( block );
 if( ! TSSB )
  throw( std::invalid_argument( "TwoStageStochasticBlockSolution::read: "
				"block is not a TwoStageStochasticBlock" ) );

 // read here_and_now variables- - - - - - - - - - - - - - - - - - - - - - -
 if( ! v_here_and_now.empty() ) {
  auto b0 = TSSB->get_first_stage_block( 0 );
  auto & ptshanv = TSSB->get_paths_to_static_here_and_now_vars();
  v_here_and_now.resize( ptshanv.size() );
  for( std::size_t i = 0 ; i < ptshanv.size() ; ++i ) {
   auto nv = ptshanv[ i ]->get_number_elements< ColVariable >( b0 );
   v_here_and_now[ i ].resize( nv );
   for( std::size_t j = 0 ; j < nv ; ++j )
    v_here_and_now[ i ][ j ] =
     ptshanv[ i ]->get_element< ColVariable >( b0 , j )->get_value();
   }
  }

 // read scenario solutions- - - - - - - - - - - - - - - - - - - - - - - - -
 if( ! v_scenario_solutions.empty() ) {
  auto ns = TSSB->get_number_scenarios();
  v_scenario_solutions.resize( ns , nullptr );
  for( Block::Index i = 0 ; i < ns ; ++i ) {
   delete v_scenario_solutions[ i ];
   v_scenario_solutions[ i ] =
            TSSB->get_sub_Block( i )->get_Solution( f_inner_Config , false );
   }
  }

 // read the dual variables of non-anticipativity constraints - - - - - - - -
 // if the constraints have not been generated there is nothing to read
 if( ! v_dual_values.empty() ) {
  const auto & hnc = TSSB->here_and_now_const;
  v_dual_values.clear();
  for( std::size_t t = 0 ; t < hnc.shape()[ 0 ] ; ++t )
   for( std::size_t i = 0 ; i < hnc.shape()[ 1 ] ; ++i ) {
    std::vector< double > dv( hnc[ t ][ i ].size() );
    for( std::size_t j = 0 ; j < dv.size() ; ++j )
     dv[ j ] = hnc[ t ][ i ][ j ].get_dual();
    v_dual_values.push_back( std::move( dv ) );
    }
  }

 }  // end( TwoStageStochasticBlockSolution::read )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlockSolution::write( Block * block )
{
 auto TSSB = dynamic_cast< TwoStageStochasticBlock * >( block );
 if( ! TSSB )
  throw( std::invalid_argument( "TwoStageStochasticBlockSolution::write: "
				"block is not a TwoStageStochasticBlock" ) );

 // write here_and_now variables - - - - - - - - - - - - - - - - - - - - - -
 if( ! v_here_and_now.empty() ) {
  auto b0 = TSSB->get_first_stage_block( 0 );
  auto & ptshanv = TSSB->get_paths_to_static_here_and_now_vars();
  if( v_here_and_now.size() != ptshanv.size() )
   throw( std::invalid_argument( "TwoStageStochasticBlockSolution::write: "
				 "inconsistent number of groups of h&n "
				 "variables" ) );

  for( std::size_t i = 0 ; i < ptshanv.size() ; ++i ) {
   auto nv = ptshanv[ i ]->get_number_elements< ColVariable >( b0 );
   if( v_here_and_now[ i ].size() != nv )
    throw( std::invalid_argument( "TwoStageStochasticBlockSolution::write: "
				  "inconsistent number of h&n variables "
				  "in group " + std::to_string( i ) ) );

   for( Block::Index j = 0 ; j < nv ; ++j )
    ptshanv[ i ]->get_element< ColVariable >( b0 , j )->set_value(
                                                    v_here_and_now[ i ][ j ] );
   }
  }

 // write scenario solutions - - - - - - - - - - - - - - - - - - - - - - - -
 if( ! v_scenario_solutions.empty() ) {
  auto ns = TSSB->get_number_scenarios();
  if( v_scenario_solutions.size() != ns )
   throw( std::invalid_argument( "TwoStageStochasticBlockSolution::write: "
				 "inconsistent scenarios number" ) );

  for( Block::Index i = 0 ; i < ns ; ++i )
   v_scenario_solutions[ i ]->write( TSSB->get_sub_Block( i ) );
  }

 // write the dual variables of non-anticipativity constraints- - - - - - - -
 if( ! v_dual_values.empty() ) {
  auto & hnc = TSSB->here_and_now_const;
  if( v_dual_values.size() != hnc.shape()[ 0 ] * hnc.shape()[ 1 ] )
   throw( std::invalid_argument( "TwoStageStochasticBlockSolution::write: "
				 "inconsistent number of groups of dual "
				 "values of the here-and-now constraints" ) );
  auto dv = v_dual_values.begin();
  for( std::size_t t = 0 ; t < hnc.shape()[ 0 ] ; ++t )
   for( std::size_t i = 0 ; i < hnc.shape()[ 1 ] ; ++i , ++dv ) {
    if( dv->size() != hnc[ t ][ i ].size() )
     throw( std::invalid_argument( "TwoStageStochasticBlockSolution::write: "
				   "inconsistent number of dual values of "
				   "the here-and-now constraints" ) );
    for( std::size_t j = 0 ; j < dv->size() ; ++j )
     hnc[ t ][ i ][ j ].set_dual( ( *dv )[ j ] );
    }
  }

 }  // end( TwoStageStochasticBlockSolution::write )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlockSolution::serialize(
					      netCDF::NcGroup & group ) const
{
 // call the method of the base class
 Solution::serialize( group );

 // serialize the here_and_now variables- - - - - - - - - - - - - - - - - - -
 if( ! v_here_and_now.empty() ) {
  int tmnhan = 0;
  for( auto hani : v_here_and_now )
   tmnhan += hani.size();

  auto TNHaN = group.addDim( "TotalNumberHereAndNow" , tmnhan );

  if( v_here_and_now.size() == 1 )
   ::serialize< double >( group , "HereAndNow" , netCDF::NcDouble() ,
			  TNHaN , v_here_and_now[ 0 ] );
  else {
   auto NHaNG = group.addDim( "NumberHereAndNowGroups" ,
			      v_here_and_now.size() );

   ::serialize< double >( group , "HereAndNow" , netCDF::NcDouble() ,
			  "HereAndNowStart" , v_here_and_now ,
			  TNHaN , NHaNG );
   }
  }

 // serialize the scenario solutions - - - - - - - - - - - - - - - - - - - -
 if( ! v_scenario_solutions.empty() ) {
  auto NS = group.addDim( "NumberScenarios" , v_scenario_solutions.size() );

  if( f_scenario_solution_fprefix.empty() ) {  // group-based format
   std::vector< std::string > names( v_scenario_solutions.size() );
   for( std::size_t i = 0 ; i < names.size() ; ++i )
    names[ i ] = "ScenarioSolution_" + std::to_string( i );
   // stacked in one group, so that the groups of the file are those of one
   // scenario [see write_stacked()]
   write_stacked( group , "ScenarioSolution" , names ,
		  [ & ]( std::size_t i , netCDF::NcGroup & g ) {
		   v_scenario_solutions[ i ]->serialize( g ); } );
   }
  else {                                       // file-based format
   for( std::size_t i = 0 ; i < v_scenario_solutions.size() ; ++i ) {
    std::string sfn = f_scenario_solution_fprefix + "_" +
                      std::to_string( i ) + ".nc4";
    v_scenario_solutions[ i ]->serialize( sfn );
    }
   }
  }

 // serialize the dual variables of non-anticipativity constraints - - - - -
 if( ! v_dual_values.empty() ) {
  int tnd = 0;
  for( const auto & dvi : v_dual_values )
   tnd += dvi.size();

  auto TND = group.addDim( "TotalNumberNonAnticipativityDuals" , tnd );
  auto NDG = group.addDim( "NumberNonAnticipativityDualGroups" ,
			   v_dual_values.size() );
  ::serialize< double >( group , "NonAnticipativityDuals" ,
			 netCDF::NcDouble() , "NonAnticipativityDualsStart" ,
			 v_dual_values , TND , NDG );
  }

 }  // end( TwoStageStochasticBlockSolution::serialize( NcGroup & ) )

/*--------------------------------------------------------------------------*/

TwoStageStochasticBlockSolution * TwoStageStochasticBlockSolution::scale(
						        double factor ) const
{
 auto sol = clone();  // create a copy of this TwoStageStochasticBlockSolution

 if( factor == 1 )
  return( sol );

 for( auto & hani : sol->v_here_and_now )
  for( auto & hanij : hani )
   hanij *= factor;

 for( auto & ssi : sol->v_scenario_solutions ) {
  if( ! ssi )
   continue;
  auto scenario_solution = ssi;
  ssi = scenario_solution->scale( factor );
  delete scenario_solution;
  }

 for( auto & dvi : sol->v_dual_values )
  for( auto & dvij : dvi )
   dvij *= factor;

 return( sol );

 }  // end( TwoStageStochasticBlockSolution::scale )

/*--------------------------------------------------------------------------*/

void TwoStageStochasticBlockSolution::sum( const Solution * solution ,
						        double multiplier )
{
 auto TSSBS = dynamic_cast< const TwoStageStochasticBlockSolution * >(
								  solution );
 if( ! TSSBS )
  throw( std::invalid_argument( "TwoStageStochasticBlockSolution::sum: "
				"solution not a "
				"TwoStageStochasticBlockSolution" ) );

 if( v_here_and_now.size() != TSSBS->v_here_and_now.size() )
  throw( std::invalid_argument( "TwoStageStochasticBlockSolution::sum: "
				"inconsistent here-and-now groups" ) );

 for( std::size_t i = 0 ; i < v_here_and_now.size() ; ++i ) {
  if( v_here_and_now[ i ].size() != TSSBS->v_here_and_now[ i ].size() )
   throw( std::invalid_argument( "TwoStageStochasticBlockSolution::sum: "
				 "inconsistent here-and-now group "
				 + std::to_string( i ) ) );

  for( std::size_t j = 0 ; j < v_here_and_now[ i ].size() ; ++j )
   v_here_and_now[ i ][ j ] += multiplier * TSSBS->v_here_and_now[ i ][ j ];
  }

 if( v_scenario_solutions.size() != TSSBS->v_scenario_solutions.size() )
  throw( std::invalid_argument( "TwoStageStochasticBlockSolution::sum: "
				"inconsistent number of scenarios" ) );

 for( std::size_t i = 0 ; i < v_scenario_solutions.size() ; ++i )
  v_scenario_solutions[ i ]->sum( TSSBS->v_scenario_solutions[ i ] ,
				  multiplier );

 if( v_dual_values.size() != TSSBS->v_dual_values.size() )
  throw( std::invalid_argument(
	     "TwoStageStochasticBlockSolution::sum: "
	     "inconsistent number of groups of dual values" ) );

 for( std::size_t i = 0 ; i < v_dual_values.size() ; ++i ) {
  if( v_dual_values[ i ].size() != TSSBS->v_dual_values[ i ].size() )
   throw( std::invalid_argument( "TwoStageStochasticBlockSolution::sum: "
				 "inconsistent number of dual values" ) );
  for( std::size_t j = 0 ; j < v_dual_values[ i ].size() ; ++j )
   v_dual_values[ i ][ j ] += multiplier * TSSBS->v_dual_values[ i ][ j ];
  }

 }  // end( TwoStageStochasticBlockSolution::sum )

/*--------------------------------------------------------------------------*/

TwoStageStochasticBlockSolution * TwoStageStochasticBlockSolution::clone(
						        bool empty ) const
{
 auto sol = new TwoStageStochasticBlockSolution();

 // the same Configuration
 sol->set_inner_Config( f_inner_Config );
 sol->f_scenario_solution_fprefix = f_scenario_solution_fprefix;

 if( ! empty ) {
  sol->v_here_and_now = v_here_and_now;
  sol->v_scenario_solutions.resize( v_scenario_solutions.size() );
  for( std::size_t i = 0 ; i < v_scenario_solutions.size() ; ++i )
   if( v_scenario_solutions[ i ] )
    sol->v_scenario_solutions[ i ] = v_scenario_solutions[ i ]->clone();
  sol->v_dual_values = v_dual_values;
  }

 return( sol );

 }  // end( TwoStageStochasticBlockSolution::clone )

/*--------------------------------------------------------------------------*/
/*---------------- End File TwoStageStochasticBlock.cpp --------------------*/
/*--------------------------------------------------------------------------*/
