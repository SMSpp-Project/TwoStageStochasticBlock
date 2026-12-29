/*--------------------------------------------------------------------------*/
/*----------------------------- File test.cpp ------------------------------*/
/*--------------------------------------------------------------------------*/
/** @file
 * Simple test on TwoStageStochasticBlock.
 *
 * \author Benoît Tran \n
 *         Dipartimento di Informatica \n
 *         Universita' di Pisa \n
 *
 * \copyright &copy; by Benoît Tran
 */
/*--------------------------------------------------------------------------*/
/*------------------------------ INCLUDES ----------------------------------*/
/*--------------------------------------------------------------------------*/

#include "SMSTerminate.h"
#include "TwoStageStochasticBlock.h"

#include "AbstractBlock.h"

#include "FRealObjective.h"

#include "LinearFunction.h"

#include "PolyhedralFunction.h"

#include "SMSnetCDF.h"

#include <cstdio>
#include <iostream>
#include <set>
#include <sstream>

/*--------------------------------------------------------------------------*/
/*-------------------------------- USING -----------------------------------*/
/*--------------------------------------------------------------------------*/

using namespace std;
using namespace SMSpp_di_unipi_it;

/*--------------------------------------------------------------------------*/
/*----------------------------- TEST HELPERS -------------------------------*/
/*--------------------------------------------------------------------------*/

using Index = Block::Index;

/// an AbstractBlock that deletes its Objective, which an AbstractBlock does
/// not do with one given to it by set_objective() [see Block::set_objective()]

class OwnBlock : public AbstractBlock {
 public:
 explicit OwnBlock( Block * father = nullptr ) : AbstractBlock( father ) {}
 ~OwnBlock() override {
  const auto obj = get_objective();
  reset_objective();
  delete obj;
  }
 };

/*--------------------------------------------------------------------------*/
/// a TwoStageStochasticBlock whose scenarios and paths are given in C++

class TestTSSB : public TwoStageStochasticBlock {
 public:
 using TwoStageStochasticBlock::here_and_now_const;

 /// adds a scenario holding n ColVariable x, minimising sum_j x_j if
 /// linear, max_j x_j otherwise; returns x

 std::vector< ColVariable > * add_scenario( Index n , bool linear ) {
  auto b = new OwnBlock( this );
  auto x = new std::vector< ColVariable >( n );
  b->add_static_variable( *x , "x" );
  // which b deletes [see BaseGroup::set_storage_deleter()]
  b->get_static_variable_groups().back()->set_storage_deleter(
					       [ x ]( void ) { delete x; } );
  Function * f;
  if( linear ) {
   LinearFunction::v_coeff_pair cp;
   for( auto & xj : *x )
    cp.push_back( { & xj , 1.0 } );
   f = new LinearFunction( std::move( cp ) );
   }
  else {
   PolyhedralFunction::VarVector vx;
   PolyhedralFunction::MultiVector A;
   for( Index j = 0 ; j < n ; ++j ) {
    vx.push_back( & ( *x )[ j ] );
    A.push_back( PolyhedralFunction::RealVector( n , 0.0 ) );
    A.back()[ j ] = 1.0;
    }
   f = new PolyhedralFunction( std::move( vx ) , std::move( A ) ,
                               PolyhedralFunction::RealVector( n , 0.0 ) );
   }
  b->set_objective( new FRealObjective( b , f ) , eNoMod );
  v_Block.push_back( b );
  ++f_number_scenarios;
  return( x );
  }

 /// the here-and-now Variable are the given elements of x in each scenario

 void set_here_and_now( std::vector< ColVariable > * x0 ,
                        std::vector< Index > subset ) {
  auto path = new AbstractPath( & ( *x0 )[ 0 ] , v_Block[ 0 ] );
  path->set_last_node_subset( std::move( subset ) );
  v_paths_to_static_vars.emplace_back( path );
  }

 /// the scenarios have the given probabilities

 void set_probabilities( const std::vector< double > & p ) {
  auto dss = new DiscreteScenarioSet();
  dss->load_from_memory( std::vector< std::vector< double > >( p.size() ,
                                                               { 0.0 } ) , p );
  set_scenario_generator( dss );
  }
 };

/*--------------------------------------------------------------------------*/
/// a first-stage path on the non-contiguous subset { 0 , 2 } of x must tie,
/// return, read and write x[ 0 ] and x[ 2 ] of each scenario, and nothing else

bool test_path_subset( void ) {
 const std::vector< Index > subset = { 0 , 2 };
 const Index NS = 3;

 TestTSSB tssb;
 std::vector< std::vector< ColVariable > * > x;
 for( Index s = 0 ; s < NS ; ++s )
  x.push_back( tssb.add_scenario( 4 , true ) );
 tssb.set_here_and_now( x[ 0 ] , subset );

 tssb.generate_abstract_variables();
 tssb.generate_abstract_constraints();

 // the first-stage Variable are x[ 0 ] and x[ 2 ] of scenario 0
 auto fsv = tssb.get_first_stage_variables();
 if( fsv.size() != subset.size() )
  return( false );
 for( Index j = 0 ; j < subset.size() ; ++j )
  if( fsv[ j ] != & ( *x[ 0 ] )[ subset[ j ] ] )
   return( false );

 // the j-th non-anticipativity constraint of each pair of scenarios ties
 // x[ subset[ j ] ] of the two, and nothing else
 const auto & hnc = tssb.here_and_now_const;
 if( ( hnc.shape()[ 0 ] != NS - 1 ) || ( hnc.shape()[ 1 ] != 1 ) )
  return( false );
 std::set< Variable * > tied;
 for( Index t = 0 ; t < NS - 1 ; ++t ) {
  if( hnc[ t ][ 0 ].size() != subset.size() )
   return( false );
  for( Index j = 0 ; j < subset.size() ; ++j ) {
   auto lf = dynamic_cast< LinearFunction * >(
                                       hnc[ t ][ 0 ][ j ].get_function() );
   if( ( ! lf ) || ( lf->get_num_active_var() != 2 ) )
    return( false );
   for( Index k = 0 ; k < 2 ; ++k ) {
    auto v = lf->get_active_var( k );
    bool ok = false;
    for( Index s = 0 ; s < NS ; ++s )
     ok |= ( v == & ( *x[ s ] )[ subset[ j ] ] );
    if( ! ok )
     return( false );
    tied.insert( v );
    }
   }
  }
 if( tied.size() != NS * subset.size() )
  return( false );

 // the Solution reads the values of x[ 0 ] and x[ 2 ] of scenario 0 ...
 for( Index j = 0 ; j < 4 ; ++j )
  ( *x[ 0 ] )[ j ].set_value( j + 1 );
 const char * fn = "TSSB_test_solution.nc4";
 bool ok = true;
 {
  netCDF::NcFile file( fn , netCDF::NcFile::replace );
  auto sol = tssb.get_Solution();
  auto read = file.addGroup( "Read" );
  sol->serialize( read );
  delete sol;
  std::vector< double > han( subset.size() );
  read.getVar( "HereAndNow" ).getVar( han.data() );
  ok = ( han[ 0 ] == 1 ) && ( han[ 1 ] == 3 );

  // ... and writes them back there
  auto write = file.addGroup( "Write" );
  auto dim = write.addDim( "TotalNumberHereAndNow" , subset.size() );
  std::vector< double > val = { 10 , 30 };
  write.addVar( "HereAndNow" , netCDF::NcDouble() , dim ).putVar(
                                                               val.data() );
  TwoStageStochasticBlockSolution wsol;
  wsol.deserialize( write );
  for( auto & xj : *x[ 0 ] )
   xj.set_value( 0 );
  wsol.write( & tssb );
  const std::vector< double > exp = { 10 , 0 , 30 , 0 };
  for( Index j = 0 ; j < 4 ; ++j )
   ok &= ( ( *x[ 0 ] )[ j ].get_value() == exp[ j ] );
 }
 std::remove( fn );

 return( ok );
 }

/*--------------------------------------------------------------------------*/
/// the probability of a scenario is the weight of its Objective [see
/// Block::set_objective_weight()], whatever the Objective, its data being
/// left as they are; a probability of 1 is a weight of 1

bool test_unweighted_objective( void ) {
 for( bool linear : { true , false } ) {
  TestTSSB tssb;
  tssb.add_scenario( 2 , linear );
  tssb.add_scenario( 2 , linear );
  tssb.set_probabilities( { 0.25 , 0.75 } );
  tssb.generate_objective();
  for( Index s = 0 ; s < 2 ; ++s )
   if( tssb.get_sub_Block( s )->get_objective_weight() !=
       ( s ? 0.75 : 0.25 ) )
    return( false );
  if( linear ) {
   auto obj = static_cast< FRealObjective * >(
                                  tssb.get_sub_Block( 0 )->get_objective() );
   if( static_cast< LinearFunction * >( obj->get_function() )->
                                               get_coefficient( 0 ) != 1 )
    return( false );
   }
  }

 // a probability of 1, and a generator that replaces another
 TestTSSB tssb;
 tssb.add_scenario( 2 , false );
 tssb.set_probabilities( { 1.0 } );
 if( tssb.get_sub_Block( 0 )->get_objective_weight() != 1 )
  return( false );
 tssb.add_scenario( 2 , true );
 tssb.set_probabilities( { 0.5 , 0.5 } );
 tssb.set_probabilities( { 0.2 , 0.8 } );
 return( ( tssb.get_sub_Block( 0 )->get_objective_weight() == 0.2 ) &&
         ( tssb.get_sub_Block( 1 )->get_objective_weight() == 0.8 ) );
 }

/*--------------------------------------------------------------------------*/
/// a first-stage path to an element that does not exist, here past the end
/// of x, must throw rather than tie a Variable that is not there

bool test_path_past_end( void ) {
 TestTSSB tssb;
 auto x0 = tssb.add_scenario( 4 , true );
 tssb.add_scenario( 4 , true );
 tssb.set_here_and_now( x0 , { 0 , 4 } );

 tssb.generate_abstract_variables();
 try { tssb.generate_abstract_constraints(); }
 catch( const std::invalid_argument & ) { return( true ); }
 return( false );
 }

/*--------------------------------------------------------------------------*/
/// the coupling of the Benders form is u - z = 0 by default and u - z <= 0
/// when bit 1 of the f_static_constraints_Configuration declares the
/// recourse monotone, bit 0 still choosing the non-anticipativity alone,
/// and the form gives the leaves back to the TwoStageStochasticBlock

bool test_link_sense( void ) {
 for( int value : { 0 , 1 , 2 , 3 } ) {
  TestTSSB tssb;
  auto x0 = tssb.add_scenario( 3 , true );
  tssb.add_scenario( 3 , true );
  tssb.add_scenario( 3 , true );
  tssb.set_here_and_now( x0 , { 0 , 2 } );

  std::istringstream cfg( "BlockConfig 0 2 * SimpleConfiguration<int> " +
			  std::to_string( value ) +
			  " * * * * * * * * *" );
  tssb.set_BlockConfig( static_cast< BlockConfig * >(
				       Configuration::deserialize( cfg ) ) );
  tssb.generate_abstract_variables();
  tssb.generate_abstract_constraints();
  tssb.generate_objective();

  // bit 0 alone chooses the non-anticipativity: x^0 - x^s, x^{s-1} - x^s
  auto & nac = tssb.here_and_now_const;
  auto lf = static_cast< LinearFunction * >(
				       nac[ 1 ][ 0 ][ 0 ].get_function() );
  const bool seq = ( lf->get_v_var()[ 0 ].first != & ( *x0 )[ 0 ] );
  if( seq != bool( value & 1 ) )
   return( false );

  const double lhs = ( value & 2 ) ? - Inf< double >() : 0;
  auto rows_ok = [ & ]( Block * b , Index groups ) {
   if( b->get_dynamic_constraint_groups().size() != groups )
    return( false );
   for( const auto & g : b->get_dynamic_constraint_groups() ) {
    Index nr = 0;
    bool ok = true;
    g->for_each_as< FRowConstraint >( [ & ]( FRowConstraint & c ) {
     ++nr;
     ok &= ( c.get_lhs() == lhs ) && ( c.get_rhs() == 0 );
     } );
    if( ( ! ok ) || ( nr != 2 ) )
     return( false );
    }
   return( true );
   };

  auto bf = tssb.get_Benders_form();
  bool ok = bf && ( bf->get_nested_Blocks().size() == 3 );
  if( ok )
   for( auto sb : bf->get_nested_Blocks() )
    ok &= rows_ok( sb , 1 );
  tssb.give_back_Benders_form( bf );
  if( ! ok )
   return( false );

  // the leaves are back, with the cost of the design
  for( Index s = 0 ; s < 3 ; ++s ) {
   if( tssb.get_sub_Block( s )->get_f_Block() != & tssb )
    return( false );
   auto obj = static_cast< FRealObjective * >(
				  tssb.get_sub_Block( s )->get_objective() );
   auto of = static_cast< LinearFunction * >( obj->get_function() );
   if( ( of->get_coefficient( 0 ) != 1 ) ||
       ( of->get_coefficient( 2 ) != 1 ) )
    return( false );
   }
  }
 return( true );
 }

/*--------------------------------------------------------------------------*/
/// a SimpleConfiguration< int > that counts how many of its kind are alive

class CountCfg : public SimpleConfiguration< int > {
 public:
 static inline int alive = 0;

 explicit CountCfg( int v ) : SimpleConfiguration< int >( v ) { ++alive; }

 ~CountCfg() override { --alive; }

 [[nodiscard]] CountCfg * clone( void ) const override {
  return( new CountCfg( f_value ) );
  }
 };

/*--------------------------------------------------------------------------*/
/// the TwoStageStochasticBlockSolution keeps a copy of its own of the inner
/// Configuration, deleted with it: it reads the Solution of the scenarios
/// after the Configuration given to get_Solution() is deleted, and clone()
/// copies it; scale() scales the Solution of the scenarios

bool test_solution_inner_config( void ) {
 TestTSSB tssb;
 auto x0 = tssb.add_scenario( 2 , true );
 auto x1 = tssb.add_scenario( 2 , true );
 for( Index j = 0 ; j < 2 ; ++j ) {
  ( *x0 )[ j ].set_value( j + 1 );
  ( *x1 )[ j ].set_value( j + 3 );
  }

 using SCPIC = SimpleConfiguration< std::pair< int , Configuration * > >;
 auto solc = new SCPIC( std::pair< int , Configuration * >( 2 ,
							new CountCfg( 0 ) ) );
 auto sol = tssb.get_Solution( solc , true );
 bool ok = ( CountCfg::alive == 2 );
 delete solc;  // the Configuration of the caller, and its inner one
 ok &= ( CountCfg::alive == 1 );
 sol->read( & tssb );

 auto e = sol->clone( true );
 ok &= ( CountCfg::alive == 2 );
 delete e;
 ok &= ( CountCfg::alive == 1 );

 auto s2 = sol->scale( 2 );
 s2->write( & tssb );
 for( Index j = 0 ; j < 2 ; ++j )
  ok &= ( ( *x0 )[ j ].get_value() == 2 * ( j + 1 ) ) &&
        ( ( *x1 )[ j ].get_value() == 2 * ( j + 3 ) );
 delete s2;
 delete sol;
 ok &= ( CountCfg::alive == 0 );

 // the inner SimpleConfiguration< int > of the bits from 3 on, here a
 // ColRowSolution of each scenario
 SimpleConfiguration< int > c( 2 + ( 2 << 3 ) );
 auto si = tssb.get_Solution( & c , false );
 for( auto & xj : *x0 )
  xj.set_value( 0 );
 si->write( & tssb );
 delete si;
 for( Index j = 0 ; j < 2 ; ++j )
  ok &= ( ( *x0 )[ j ].get_value() == 2 * ( j + 1 ) );

 return( ok );
 }

/*--------------------------------------------------------------------------*/
/// an AbstractBlock that refuses any abstract Modification, as a :Block
/// keeping a physical representation does with those it does not know, and
/// whose deserialize() fails at the call s_fail_at (none if 0)

class PickyBlock : public AbstractBlock {
 public:
 static inline int s_calls = 0;    ///< the calls to deserialize() so far
 static inline int s_fail_at = 0;  ///< the call that throws

 explicit PickyBlock( Block * father = nullptr ) : AbstractBlock( father ) {}

 void deserialize( const netCDF::NcGroup & group ) override {
  if( ++s_calls == s_fail_at )
   throw( std::runtime_error( "PickyBlock::deserialize: asked to fail" ) );
  AbstractBlock::deserialize( group );
  }

 void add_Modification( sp_Mod mod , ChnlName chnl = 0 ) override {
  if( mod->concerns_Block() )
   throw( std::invalid_argument( "PickyBlock::add_Modification: "
                                 "unsupported Modification" ) );
  AbstractBlock::add_Modification( mod , chnl );
  }

 SMSpp_insert_in_factory_h;
 };

SMSpp_insert_in_factory_cpp_1( PickyBlock );

/*--------------------------------------------------------------------------*/
/// a TwoStageStochasticBlock of PickyBlock with the given probabilities, in
/// the group g, as deserialize() reads it

static void write_picky_tssb( netCDF::NcGroup g ,
                              const std::vector< double > & p )
{
 g.putAtt( "type" , "TwoStageStochasticBlock" );
 g.addDim( "NumberScenarios" , p.size() );

 auto sg = g.addGroup( "StochasticBlock" );
 sg.putAtt( "type" , "StochasticBlock" );
 sg.addGroup( "Block" ).putAtt( "type" , "PickyBlock" );

 DiscreteScenarioSet dss;
 dss.load_from_memory( std::vector< std::vector< double > >( p.size() ,
                                                             { 0.0 } ) , p );
 auto dg = g.addGroup( "DiscreteScenarioSet" );
 dss.serialize( dg );
 }

/*--------------------------------------------------------------------------*/
/// deserialize() gives the probabilities as the weights of the Objective of
/// the copies with no Modification, which a :Block refusing the abstract
/// Modification it does not know would throw on

bool test_weights_no_Modification( void ) {
 PickyBlock::s_calls = PickyBlock::s_fail_at = 0;
 NcMemFile f;
 write_picky_tssb( f.addGroup( "Block_0" ) , { 0.25 , 0.75 } );

 std::unique_ptr< Block > b( Block::new_Block( f.getGroup( "Block_0" ) ,
                                               nullptr ) );
 auto tssb = dynamic_cast< TwoStageStochasticBlock * >( b.get() );
 if( ! tssb )
  return( false );

 const auto & sub = tssb->get_nested_Blocks();
 return( ( sub.size() == 2 ) &&
         ( sub[ 0 ]->get_objective_weight() == 0.25 ) &&
         ( sub[ 1 ]->get_objective_weight() == 0.75 ) );
 }

/*--------------------------------------------------------------------------*/
/// a deserialize() that throws once a copy is the inner Block of the
/// StochasticBlock leaves every Block where the destructor deletes it once:
/// new_Block() deletes the half-built TwoStageStochasticBlock and returns
/// nullptr, rather than dying of a double delete

bool test_throwing_deserialize( void ) {
 bool ok = true;
 // the 1st call is the inner Block of the StochasticBlock, the 2nd and 3rd
 // the copies of the scenarios
 for( int fail_at : { 2 , 3 } ) {
  PickyBlock::s_calls = 0;
  PickyBlock::s_fail_at = fail_at;
  NcMemFile f;
  write_picky_tssb( f.addGroup( "Block_0" ) , { 0.5 , 0.5 } );
  std::unique_ptr< Block > b( Block::new_Block( f.getGroup( "Block_0" ) ,
                                                nullptr ) );
  ok &= ( b == nullptr ) && ( PickyBlock::s_calls == fail_at );
  }
 PickyBlock::s_fail_at = 0;
 return( ok );
 }

/*--------------------------------------------------------------------------*/
/*--------------------------------- MAIN -----------------------------------*/
/*--------------------------------------------------------------------------*/

int main( int argc , char ** argv )
{
 // override the default terminate handler to print the exception message
 std::set_terminate( smspp_terminate );

 cout << "=== TwoStageStochasticBlock Factory Test ===" << endl << endl;

 // Test 1: Direct construction
 cout << "Test 1: Direct construction...";
 auto * tssb1 = new TwoStageStochasticBlock();
 if( tssb1 ) {
  cout << " SUCCESS" << endl;
  delete tssb1;
 } else {
  cout << " FAILED" << endl;
  return( 1 );
 }

 // Test 2: Factory registration check
 cout << "Test 2: Factory registration...";
 try {
  auto * tssb2 = dynamic_cast< TwoStageStochasticBlock * >(
   Block::new_Block( "TwoStageStochasticBlock" , nullptr ) );
  if( tssb2 ) {
   cout << " SUCCESS" << endl;
   delete tssb2;
  } else {
   cout << " FAILED: wrong type" << endl;
   return( 1 );
  }
 } catch( const exception & e ) {
  cout << " FAILED: " << e.what() << endl;
  return( 1 );
 }

 // Test 3: first-stage path on a non-contiguous subset
 cout << "Test 3: first-stage path on a subset...";
 if( test_path_subset() )
  cout << " SUCCESS" << endl;
 else {
  cout << " FAILED" << endl;
  return( 1 );
  }

 // Test 4: probabilities as the weights of the Objective
 cout << "Test 4: probabilities as weights...";
 if( test_unweighted_objective() )
  cout << " SUCCESS" << endl;
 else {
  cout << " FAILED" << endl;
  return( 1 );
  }

 // Test 5: first-stage path past the end of its group
 cout << "Test 5: first-stage path past the end...";
 if( test_path_past_end() )
  cout << " SUCCESS" << endl;
 else {
  cout << " FAILED" << endl;
  return( 1 );
  }

 // Test 6: the inner Configuration of the Solution is its own
 cout << "Test 6: inner Configuration of the Solution...";
 if( test_solution_inner_config() )
  cout << " SUCCESS" << endl;
 else {
  cout << " FAILED" << endl;
  return( 1 );
  }

 // Test 7: the probabilities as weights with no Modification
 cout << "Test 7: weights of a Block being read...";
 if( test_weights_no_Modification() )
  cout << " SUCCESS" << endl;
 else {
  cout << " FAILED" << endl;
  return( 1 );
  }

 // Test 8: a deserialize() that throws
 cout << "Test 8: deserialize() that throws...";
 if( test_throwing_deserialize() )
  cout << " SUCCESS" << endl;
 else {
  cout << " FAILED" << endl;
  return( 1 );
  }

 // Test 9: the sense of the coupling of the Benders form
 cout << "Test 9: sense of the coupling of the Benders form...";
 if( test_link_sense() )
  cout << " SUCCESS" << endl;
 else {
  cout << " FAILED" << endl;
  return( 1 );
  }

 // Test 10: Load from nc4 file if provided
 if( argc > 1 ) {
  cout << "Test 10: Loading from " << argv[ 1 ] << "...";
  try {
   netCDF::NcFile dataFile( argv[ 1 ] , netCDF::NcFile::read );
   auto * block = Block::new_Block( dataFile , nullptr );
   if( block ) {
    auto * tssb3 = dynamic_cast< TwoStageStochasticBlock * >( block );
    if( tssb3 ) {
     cout << " SUCCESS (scenarios: " << tssb3->get_number_scenarios() << ")"
          << endl;
    } else {
     cout << " FAILED: not a TwoStageStochasticBlock" << endl;
    }
    delete block;
   } else {
    cout << " FAILED: new_Block returned nullptr" << endl;
    return( 1 );
   }
  } catch( const exception & e ) {
   cout << " FAILED: " << e.what() << endl;
   return( 1 );
  }
 }

 cout << endl << "=== All tests passed ===" << endl;
 return( 0 );
}

/*--------------------------------------------------------------------------*/
/*--------------------------- End File test.cpp ----------------------------*/
/*--------------------------------------------------------------------------*/
